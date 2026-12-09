/*
 * Copyright (C) 2026 Wine Project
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

#ifndef _INC_DEVOBJ
#define _INC_DEVOBJ

#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <winreg.h>
#include <setupapi.h>
#include <cfgmgr32.h>

#ifdef _WIN64
#pragma pack(push,8)
#else
#pragma pack(push,1)
#endif

#ifndef DICLASSPROP_INSTALLER
#define DICLASSPROP_INSTALLER 0x00000001
#define DICLASSPROP_INTERFACE 0x00000002
#endif

#ifndef SPCRP_UPPERFILTERS
#define SPCRP_UPPERFILTERS    0x00000011
#define SPCRP_LOWERFILTERS    0x00000012
#define SPCRP_SECURITY        0x00000017
#define SPCRP_SECURITY_SDS    0x00000018
#define SPCRP_DEVTYPE         0x00000019
#define SPCRP_EXCLUSIVE       0x0000001a
#define SPCRP_CHARACTERISTICS 0x0000001b
#endif

#define DOINT_ACTIVE  0x00000001
#define DOINT_DEFAULT 0x00000002
#define DOINT_REMOVED 0x00000004

#define DODF_PHANTOM    0x00000001
#define DODF_REGISTERED 0x00000002

#define DO_CALLBACK_REASON_DELETE 1
#define DO_CALLBACK_REASON_UPDATE 2

typedef struct _DO_DEVINFO_DATA
{
    DWORD     cbSize;
    GUID      ClassGuid;
    DWORD     DevInst;
    DWORD     Flags;
    ULONG_PTR Reserved;
    ULONG_PTR Context;
} DO_DEVINFO_DATA, *PDO_DEVINFO_DATA;

typedef struct _DO_DEVICE_INFO_DETAIL_DATA
{
    DWORD     cbSize;
    ULONG_PTR Context;
} DO_DEVICE_INFO_DETAIL_DATA, *PDO_DEVICE_INFO_DETAIL_DATA;

typedef struct _DO_DEVINFO_LIST_DETAIL_DATA
{
    DWORD    cbSize;
    GUID     ClassGuid;
    HMACHINE RemoteMachineHandle;
    WCHAR    RemoteMachineName[SP_MAX_MACHINENAME_LENGTH];
} DO_DEVINFO_LIST_DETAIL_DATA, *PDO_DEVINFO_LIST_DETAIL_DATA;

typedef struct _DO_DEVICE_INTERFACE_DATA
{
    DWORD     cbSize;
    GUID      InterfaceClassGuid;
    DWORD     Flags;
    ULONG_PTR Reserved;
} DO_DEVICE_INTERFACE_DATA, *PDO_DEVICE_INTERFACE_DATA;

typedef struct _DO_DEVICE_INTERFACE_DETAIL_DATA
{
    DWORD cbSize;
    WCHAR DevicePath[1];
} DO_DEVICE_INTERFACE_DETAIL_DATA, *PDO_DEVICE_INTERFACE_DETAIL_DATA;

typedef struct _DO_CHANGE_STATE_PARAMS
{
    DWORD StateChange;
    DWORD Scope;
    DWORD HwProfile;
} DO_CHANGE_STATE_PARAMS, *PDO_CHANGE_STATE_PARAMS;

typedef DWORD (CALLBACK *PDEVOBJ_CALLBACK)(
    DWORD Reason,
    HDEVINFO DeviceInfoList,
    PDO_DEVINFO_DATA DeviceInfoData,
    PVOID CallbackContext
);

typedef DWORD (CALLBACK *PDO_DETSIG_CMPPROC)(
    HDEVINFO DeviceInfoList,
    PDO_DEVINFO_DATA NewDeviceInfoData,
    PDO_DEVINFO_DATA ExistingDeviceInfoData,
    PVOID CompareContext
);

#pragma pack(pop)

#ifdef __cplusplus
extern "C" {
#endif

BOOL     WINAPI DevObjBuildClassInfoList( DWORD Flags, LPGUID ClassGuidList, DWORD ClassGuidListSize, PDWORD RequiredSize, PCWSTR MachineName, PVOID Reserved );
BOOL     WINAPI DevObjChangeState( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, const DO_CHANGE_STATE_PARAMS *Params, DWORD Flags );
BOOL     WINAPI DevObjClassGuidsFromName( PCWSTR ClassName, LPGUID ClassGuidList, DWORD ClassGuidListSize, PDWORD RequiredSize, PCWSTR MachineName, PVOID Reserved );
BOOL     WINAPI DevObjClassNameFromGuid( const GUID *ClassGuid, PWSTR ClassName, DWORD ClassNameSize, PDWORD RequiredSize, PCWSTR MachineName, PVOID Reserved );
HDEVINFO WINAPI DevObjCreateClassDeviceInfoList( const GUID *ClassGuid, PCWSTR Enumerator, DWORD Flags, HDEVINFO DeviceInfoList, PCWSTR MachineName );
HKEY     WINAPI DevObjCreateDevRegKey( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, DWORD Scope, DWORD HwProfile, DWORD KeyType, PBOOL AlreadyExists );
BOOL     WINAPI DevObjCreateDeviceInfo( HDEVINFO DeviceInfoList, PCWSTR DeviceName, const GUID *ClassGuid, PCWSTR DeviceDescription, DWORD CreationFlags, PDO_DEVINFO_DATA DeviceInfoData );
HDEVINFO WINAPI DevObjCreateDeviceInfoList( const GUID *ClassGuid, PCWSTR MachineName, PDEVOBJ_CALLBACK Callback, PVOID CallbackContext, PVOID Reserved );
BOOL     WINAPI DevObjCreateDeviceInterface( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, const GUID *InterfaceClassGuid, PCWSTR ReferenceString, DWORD CreationFlags, PDO_DEVICE_INTERFACE_DATA DeviceInterfaceData );
HKEY     WINAPI DevObjCreateDeviceInterfaceRegKey( HDEVINFO DeviceInfoList, PDO_DEVICE_INTERFACE_DATA DeviceInterfaceData, DWORD Reserved, REGSAM samDesired, PBOOL AlreadyExists );
BOOL     WINAPI DevObjDeleteAllInterfacesForDevice( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData );
BOOL     WINAPI DevObjDeleteDevRegKey( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, DWORD Scope, DWORD HwProfile, DWORD KeyType );
BOOL     WINAPI DevObjDeleteDevice( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, DWORD Flags, PBOOL NeedReboot );
BOOL     WINAPI DevObjDeleteDeviceInfo( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData );
BOOL     WINAPI DevObjDeleteDeviceInterfaceData( HDEVINFO DeviceInfoList, PDO_DEVICE_INTERFACE_DATA DeviceInterfaceData );
BOOL     WINAPI DevObjDeleteDeviceInterfaceRegKey( HDEVINFO DeviceInfoList, PDO_DEVICE_INTERFACE_DATA DeviceInterfaceData, DWORD Reserved );
BOOL     WINAPI DevObjDestroyDeviceInfoList( HDEVINFO DeviceInfoList );
BOOL     WINAPI DevObjEnumDeviceInfo( HDEVINFO DeviceInfoList, DWORD MemberIndex, PDO_DEVINFO_DATA DeviceInfoData );
BOOL     WINAPI DevObjEnumDeviceInterfaces( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, const GUID *InterfaceClassGuid, DWORD MemberIndex, PDO_DEVICE_INTERFACE_DATA DeviceInterfaceData );
BOOL     WINAPI DevObjGetClassDescription( const GUID *ClassGuid, PWSTR ClassDescription, DWORD ClassDescriptionSize, PDWORD RequiredSize, PCWSTR MachineName, PVOID Reserved );
BOOL     WINAPI DevObjGetClassDevs( HDEVINFO DeviceInfoList, const GUID *ClassGuid, PCWSTR Enumerator, DWORD Flags, PCWSTR MachineName, PVOID Reserved );
BOOL     WINAPI DevObjGetClassProperty( const GUID *ClassGuid, const DEVPROPKEY *PropertyKey, DEVPROPTYPE *PropertyType, PBYTE PropertyBuffer, DWORD PropertyBufferSize, PDWORD RequiredSize, DWORD Flags, PCWSTR MachineName, PVOID Reserved );
BOOL     WINAPI DevObjGetClassPropertyKeys( const GUID *ClassGuid, DEVPROPKEY *PropertyKeyArray, DWORD PropertyKeyCount, PDWORD RequiredPropertyKeyCount, DWORD Flags, PCWSTR MachineName, PVOID Reserved );
BOOL     WINAPI DevObjGetClassRegistryProperty( const GUID *ClassGuid, DWORD Property, PDWORD PropertyRegDataType, PBYTE PropertyBuffer, DWORD PropertyBufferSize, PDWORD RequiredSize, PCWSTR MachineName, PVOID Reserved );
BOOL     WINAPI DevObjGetDeviceInfoDetail( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, PDO_DEVICE_INFO_DETAIL_DATA DetailData );
BOOL     WINAPI DevObjGetDeviceInfoListClass( HDEVINFO DeviceInfoList, LPGUID ClassGuid );
BOOL     WINAPI DevObjGetDeviceInfoListDetail( HDEVINFO DeviceInfoList, PDO_DEVINFO_LIST_DETAIL_DATA DetailData );
BOOL     WINAPI DevObjGetDeviceInstanceId( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, PWSTR DeviceInstanceId, DWORD DeviceInstanceIdSize, PDWORD RequiredSize );
BOOL     WINAPI DevObjGetDeviceInterfaceAlias( HDEVINFO DeviceInfoList, PDO_DEVICE_INTERFACE_DATA DeviceInterfaceData, const GUID *AliasInterfaceClassGuid, PDO_DEVICE_INTERFACE_DATA AliasDeviceInterfaceData );
BOOL     WINAPI DevObjGetDeviceInterfaceDetail( HDEVINFO DeviceInfoList, PDO_DEVICE_INTERFACE_DATA DeviceInterfaceData, PDO_DEVICE_INTERFACE_DETAIL_DATA DetailData, DWORD DetailDataSize, PDWORD RequiredSize, PDO_DEVINFO_DATA DeviceInfoData );
BOOL     WINAPI DevObjGetDeviceInterfaceProperty( HDEVINFO DeviceInfoList, PDO_DEVICE_INTERFACE_DATA DeviceInterfaceData, const DEVPROPKEY *PropertyKey, DEVPROPTYPE *PropertyType, PBYTE PropertyBuffer, DWORD PropertyBufferSize, PDWORD RequiredSize, DWORD Flags );
BOOL     WINAPI DevObjGetDeviceInterfacePropertyKeys( HDEVINFO DeviceInfoList, PDO_DEVICE_INTERFACE_DATA DeviceInterfaceData, DEVPROPKEY *PropertyKeyArray, DWORD PropertyKeyCount, PDWORD RequiredPropertyKeyCount, DWORD Flags );
BOOL     WINAPI DevObjGetDeviceProperty( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, const DEVPROPKEY *PropertyKey, DEVPROPTYPE *PropertyType, PBYTE PropertyBuffer, DWORD PropertyBufferSize, PDWORD RequiredSize, DWORD Flags );
BOOL     WINAPI DevObjGetDevicePropertyKeys( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, DEVPROPKEY *PropertyKeyArray, DWORD PropertyKeyCount, PDWORD RequiredPropertyKeyCount, DWORD Flags );
BOOL     WINAPI DevObjGetDeviceRegistryProperty( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, DWORD Property, PDWORD PropertyRegDataType, PBYTE PropertyBuffer, DWORD PropertyBufferSize, PDWORD RequiredSize );
BOOL     WINAPI DevObjLocateDevice( HDEVINFO DeviceInfoList, PCWSTR DeviceInstanceId, PDO_DEVINFO_DATA DeviceInfoData, DWORD Flags );
HKEY     WINAPI DevObjOpenClassRegKey( const GUID *ClassGuid, REGSAM samDesired, DWORD Flags, PCWSTR MachineName, PVOID Reserved );
HKEY     WINAPI DevObjOpenDevRegKey( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, DWORD Scope, DWORD HwProfile, DWORD KeyType, REGSAM samDesired );
BOOL     WINAPI DevObjOpenDeviceInfo( HDEVINFO DeviceInfoList, PCWSTR DeviceInstanceId, DWORD OpenFlags, PBOOL AlreadyExists, PDO_DEVINFO_DATA DeviceInfoData );
BOOL     WINAPI DevObjOpenDeviceInterface( HDEVINFO DeviceInfoList, PCWSTR DevicePath, DWORD OpenFlags, PDO_DEVICE_INTERFACE_DATA DeviceInterfaceData );
HKEY     WINAPI DevObjOpenDeviceInterfaceRegKey( HDEVINFO DeviceInfoList, PDO_DEVICE_INTERFACE_DATA DeviceInterfaceData, DWORD Reserved, REGSAM samDesired );
BOOL     WINAPI DevObjRegisterDeviceInfo( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, DWORD Flags, PVOID CompareProc, PVOID CompareContext, PDO_DEVINFO_DATA DupDeviceInfoData );
BOOL     WINAPI DevObjRemoveDeviceInterface( HDEVINFO DeviceInfoList, PDO_DEVICE_INTERFACE_DATA DeviceInterfaceData );
BOOL     WINAPI DevObjRestartDevices( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, DWORD Flags );
BOOL     WINAPI DevObjSetClassProperty( const GUID *ClassGuid, const DEVPROPKEY *PropertyKey, DEVPROPTYPE PropertyType, const BYTE *PropertyBuffer, DWORD PropertyBufferSize, DWORD Flags, PCWSTR MachineName, PVOID Reserved );
BOOL     WINAPI DevObjSetClassRegistryProperty( const GUID *ClassGuid, DWORD Property, const BYTE *PropertyBuffer, DWORD PropertyBufferSize, PCWSTR MachineName, PVOID Reserved );
BOOL     WINAPI DevObjSetDeviceInfoDetail( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, const DO_DEVICE_INFO_DETAIL_DATA *DetailData );
BOOL     WINAPI DevObjSetDeviceInterfaceDefault( HDEVINFO DeviceInfoList, PDO_DEVICE_INTERFACE_DATA DeviceInterfaceData, DWORD Flags, PVOID Reserved );
BOOL     WINAPI DevObjSetDeviceInterfaceProperty( HDEVINFO DeviceInfoList, PDO_DEVICE_INTERFACE_DATA DeviceInterfaceData, const DEVPROPKEY *PropertyKey, DEVPROPTYPE PropertyType, const BYTE *PropertyBuffer, DWORD PropertyBufferSize, DWORD Flags );
BOOL     WINAPI DevObjSetDeviceProperty( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, const DEVPROPKEY *PropertyKey, DEVPROPTYPE PropertyType, const BYTE *PropertyBuffer, DWORD PropertyBufferSize, DWORD Flags );
BOOL     WINAPI DevObjSetDeviceRegistryProperty( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, DWORD Property, const BYTE *PropertyBuffer, DWORD PropertyBufferSize );
BOOL     WINAPI DevObjUninstallDevice( HDEVINFO DeviceInfoList, PDO_DEVINFO_DATA DeviceInfoData, DWORD Flags, PBOOL NeedReboot );

#ifdef __cplusplus
}
#endif

#endif /* _INC_DEVOBJ */
