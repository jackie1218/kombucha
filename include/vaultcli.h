/*
 * Copyright (C) 2026 Kombucha Contributors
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

#ifndef __WINE_VAULTCLI_H
#define __WINE_VAULTCLI_H

#include <windef.h>
#include <winbase.h>
#include <guiddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef HANDLE HVAULT;
typedef HVAULT *PHVAULT;
typedef DWORD VAULT_SCHEMA_ELEMENT_ID;

typedef enum _VAULT_ELEMENT_TYPE
{
    VaultElementType_Undefined      = -1,
    VaultElementType_Boolean        = 0,
    VaultElementType_Short          = 1,
    VaultElementType_UnsignedShort  = 2,
    VaultElementType_Int            = 3,
    VaultElementType_UnsignedInt    = 4,
    VaultElementType_Double         = 5,
    VaultElementType_Guid           = 6,
    VaultElementType_String         = 7,
    VaultElementType_ByteArray      = 8,
    VaultElementType_TimeStamp      = 9,
    VaultElementType_ProtectedArray = 10,
    VaultElementType_Attribute      = 11,
    VaultElementType_Sid            = 12,
    VaultElementType_Last           = 13
} VAULT_ELEMENT_TYPE, *PVAULT_ELEMENT_TYPE;

#define VAULT_SCHEMA_ELEMENT_ID_ILLEGAL        0
#define VAULT_SCHEMA_ELEMENT_ID_RESOURCE       1
#define VAULT_SCHEMA_ELEMENT_ID_IDENTITY       2
#define VAULT_SCHEMA_ELEMENT_ID_AUTHENTICATOR  3
#define VAULT_SCHEMA_ELEMENT_ID_TAG            4
#define VAULT_SCHEMA_ELEMENT_ID_PACKAGE_SID    5
#define VAULT_SCHEMA_ELEMENT_ID_APP_START      100
#define VAULT_SCHEMA_ELEMENT_ID_APP_END        10000

typedef struct _VAULT_BYTE_BUFFER
{
    DWORD Length;
    PBYTE Value;
} VAULT_BYTE_BUFFER, *PVAULT_BYTE_BUFFER;

typedef struct _VAULT_ITEM_ELEMENT_ATTRIBUTE
{
    PWSTR             Name;
    DWORD             Flags;
    VAULT_BYTE_BUFFER Data;
} VAULT_ITEM_ELEMENT_ATTRIBUTE, *PVAULT_ITEM_ELEMENT_ATTRIBUTE;

typedef struct _VAULT_ITEM_DATA
{
    VAULT_ELEMENT_TYPE Type;
    DWORD              Reserved;
    union
    {
        BOOLEAN                       Boolean;
        SHORT                         Short;
        USHORT                        UnsignedShort;
        LONG                          Int;
        ULONG                         UnsignedInt;
        double                        Double;
        GUID                          Guid;
        PWSTR                         String;
        VAULT_BYTE_BUFFER             ByteArray;
        VAULT_BYTE_BUFFER             ProtectedArray;
        PVAULT_ITEM_ELEMENT_ATTRIBUTE Attribute;
        PSID                          Sid;
    } Data;
} VAULT_ITEM_DATA, *PVAULT_ITEM_DATA;

typedef struct _VAULT_ITEM_ELEMENT
{
    VAULT_SCHEMA_ELEMENT_ID SchemaElementId;
    DWORD                   Reserved;
    VAULT_ELEMENT_TYPE      Type;
    DWORD                   Reserved2;
    union
    {
        BOOLEAN                       Boolean;
        SHORT                         Short;
        USHORT                        UnsignedShort;
        LONG                          Int;
        ULONG                         UnsignedInt;
        double                        Double;
        GUID                          Guid;
        PWSTR                         String;
        VAULT_BYTE_BUFFER             ByteArray;
        VAULT_BYTE_BUFFER             ProtectedArray;
        PVAULT_ITEM_ELEMENT_ATTRIBUTE Attribute;
        PSID                          Sid;
    } Data;
} VAULT_ITEM_ELEMENT, *PVAULT_ITEM_ELEMENT;

typedef struct _VAULT_ITEM_W
{
    GUID                SchemaId;
    PWSTR               pszCredentialFriendlyName;
    PVAULT_ITEM_ELEMENT pResourceElement;
    PVAULT_ITEM_ELEMENT pIdentityElement;
    PVAULT_ITEM_ELEMENT pAuthenticatorElement;
    PVAULT_ITEM_ELEMENT pPackageSid;
    FILETIME            LastModified;
    DWORD               dwFlags;
    DWORD               dwPropertiesCount;
    PVAULT_ITEM_ELEMENT pPropertyElements;
} VAULT_ITEM_W, *PVAULT_ITEM_W;

typedef struct _VAULT_ITEM_ELEMENT_SCHEMA
{
    VAULT_SCHEMA_ELEMENT_ID SchemaElementId;
    VAULT_ELEMENT_TYPE      Type;
    DWORD                   Encryption;
    DWORD                   Flags;
} VAULT_ITEM_ELEMENT_SCHEMA, *PVAULT_ITEM_ELEMENT_SCHEMA;

typedef struct _VAULT_ITEM_TYPE
{
    GUID                       SchemaId;
    PWSTR                      FriendlyName;
    PVAULT_ITEM_ELEMENT_SCHEMA Resource;
    PVAULT_ITEM_ELEMENT_SCHEMA Identity;
    PVAULT_ITEM_ELEMENT_SCHEMA Authenticator;
    DWORD                      PropertiesCount;
    PVAULT_ITEM_ELEMENT_SCHEMA Properties;
} VAULT_ITEM_TYPE, *PVAULT_ITEM_TYPE;

typedef VAULT_ITEM_TYPE VAULT_SCHEMA, *PVAULT_SCHEMA;

typedef enum _VAULT_INFORMATION_TYPE
{
    VaultInformation_Name = 1,
    VaultInformation_Type = 2,
    VaultInformation_Guid = 3,
    VaultInformation_Path = 4
} VAULT_INFORMATION_TYPE;

typedef struct _VAULT_INFORMATION
{
    VAULT_INFORMATION_TYPE Type;
    union
    {
        PWSTR VaultName;
        GUID  VaultType;
        GUID  VaultGuid;
        PWSTR VaultPath;
    } Info;
} VAULT_INFORMATION, *PVAULT_INFORMATION;

/* VaultOpenVault Flags */
#define VAULT_OPEN_NO_UI                    0x10000000

/* VaultCreateItemType / VaultDeleteItemType / VaultEnumerateItemTypes Flags */
#define VAULT_SCHEMA_FLAG_SYSTEM            0x00000001

/* VaultAddItem Flags */
#define VAULT_ADD_UPDATE_NO_AUTHENTICATOR   0x00000001
#define VAULT_ADD_ENCRYPTED_AUTHENTICATOR   0x00000020
#define VAULT_ADD_NO_ROAMING                0x00001000
#define VAULT_ADD_PUBLISH_NOTIFICATION      0x00004000

/* VaultEnumerateItems / VaultFindItems Flags */
#define VAULT_ENUMERATE_ALL_ITEMS           0x00000200
#define VAULT_ENUMERATE_EXTENDED            0x00002000

/* VAULT_ITEM_W.dwFlags */
#define VAULT_ITEM_FLAG_PROTECTED_AUTH      0x00000020
#define VAULT_ITEM_FLAG_ROAMING             0x00000040
#define VAULT_ITEM_FLAG_HAS_PACKAGE_SID     0x00000400
#define VAULT_ITEM_FLAG_HIDDEN              0x00000800

/* VAULT_ITEM_ELEMENT_SCHEMA.Flags */
#define VAULT_ELEMENT_FLAG_INDEXED          0x00000004
#define VAULT_ELEMENT_FLAG_OPTIONAL         0x00000008
#define VAULT_ELEMENT_FLAG_CASE_SENSITIVE   0x00000010

/* Well-known Vault GUID initializers */
#define VAULT_DEFAULT_WEB_VAULT_ID_INIT \
    { 0x4bf4c442, 0x9b8a, 0x41a0, { 0xb3, 0x80, 0xdd, 0x4a, 0x70, 0x4d, 0xdb, 0x28 } }
#define VAULT_DEFAULT_WINDOWS_VAULT_ID_INIT \
    { 0x77bc582b, 0xf0a6, 0x4e15, { 0x4e, 0x80, 0x61, 0x73, 0x6b, 0x6f, 0x3b, 0x29 } }
#define VAULT_WINDOWS_VAULT_TYPE_ID_INIT \
    { 0xdd73da0b, 0xfd83, 0x4712, { 0xaf, 0x8b, 0xd1, 0x53, 0xc7, 0x10, 0xc6, 0xb9 } }

/* Built-in Standard Schema GUID initializers */
#define VAULT_SCHEMA_WEB_PASSWORD_ID_INIT \
    { 0x3ccd5499, 0x87a8, 0x4b10, { 0xa2, 0x15, 0x60, 0x88, 0x88, 0xdd, 0x3b, 0x55 } }
#define VAULT_SCHEMA_SECURE_NOTE_ID_INIT \
    { 0x2f1a6504, 0x0641, 0x44cf, { 0x8b, 0xb5, 0x36, 0x12, 0xd8, 0x65, 0xf2, 0xe5 } }
#define VAULT_SCHEMA_CRED_PICKER_ID_INIT \
    { 0x154e23d0, 0xc644, 0x4e6f, { 0x8c, 0xe6, 0x50, 0x69, 0x27, 0x2f, 0x99, 0x9f } }
#define VAULT_SCHEMA_WINDOWS_PASSWORD_ID_INIT \
    { 0x3e0e35be, 0x1b77, 0x43e7, { 0xb8, 0x73, 0xae, 0xd9, 0x01, 0xb6, 0x27, 0x5b } }
#define VAULT_SCHEMA_WINDOWS_CERTIFICATE_ID_INIT \
    { 0xe69d7838, 0x91b5, 0x4fc9, { 0x89, 0xd5, 0x23, 0x0d, 0x4d, 0x4c, 0xc2, 0xbc } }
#define VAULT_SCHEMA_WINDOWS_EXTENDED_ID_INIT \
    { 0x3c886ff3, 0x2669, 0x4aa2, { 0xa8, 0xfb, 0x3f, 0x67, 0x59, 0xa7, 0x75, 0x48 } }

DWORD WINAPI VaultAddItem(HVAULT VaultHandle, PVAULT_ITEM_W Item, PVOID UsageData,
    HWND hwndOwner, DWORD Flags);
DWORD WINAPI VaultCloseVault(PHVAULT VaultHandle);
DWORD WINAPI VaultCreateItemType(HVAULT VaultHandle, VAULT_ITEM_TYPE Schema, DWORD Flags);
DWORD WINAPI VaultDeleteItemType(HVAULT VaultHandle, LPGUID SchemaId, DWORD Flags);
DWORD WINAPI VaultEnumerateItemTypes(HVAULT VaultHandle, DWORD Flags, PDWORD Count,
    PVAULT_ITEM_TYPE *Schemas);
DWORD WINAPI VaultEnumerateItems(HVAULT VaultHandle, DWORD Flags, PDWORD ItemsCount,
    PVOID *Items);
DWORD WINAPI VaultEnumerateVaults(DWORD Flags, PDWORD VaultsCount, LPGUID *VaultGuids);
DWORD WINAPI VaultFindItems(HVAULT VaultHandle, LPGUID SchemaId, PVAULT_ITEM_ELEMENT Element,
    HWND hwndOwner, DWORD Flags, PDWORD ItemsCount, PVOID *Items);
VOID  WINAPI VaultFree(PVOID Memory);
DWORD WINAPI VaultGetInformation(HVAULT VaultHandle, DWORD Flags, PVAULT_INFORMATION Information);
DWORD WINAPI VaultGetItem(HVAULT VaultHandle, LPGUID SchemaId, PVAULT_ITEM_ELEMENT Resource,
    PVAULT_ITEM_ELEMENT Identity, PVAULT_ITEM_ELEMENT PackageSid, HWND hwndOwner,
    DWORD Flags, PVAULT_ITEM_W *Item);
DWORD WINAPI VaultGetItemType(HVAULT VaultHandle, LPGUID SchemaId, DWORD Flags,
    PVAULT_ITEM_TYPE *Schema);
DWORD WINAPI VaultOpenVault(LPGUID VaultGuid, DWORD Flags, PHVAULT VaultHandle);
DWORD WINAPI VaultRemoveItem(HVAULT VaultHandle, LPGUID SchemaId, PVAULT_ITEM_ELEMENT Resource,
    PVAULT_ITEM_ELEMENT Identity, PVAULT_ITEM_ELEMENT PackageSid, DWORD Flags);

#ifdef __cplusplus
}
#endif

#endif /* __WINE_VAULTCLI_H */
