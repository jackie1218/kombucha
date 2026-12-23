/*
 * Conformance test suite for vaultcli.dll
 *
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

#define COBJMACROS
#include <stdio.h>
#include <stdarg.h>
#include <stddef.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winerror.h"
#include "initguid.h"
#include "objbase.h"
#include "winstring.h"
#include "roapi.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Storage_Streams
#include "windows.storage.streams.h"
#define WIDL_using_Windows_System
#include "windows.system.h"
#define WIDL_using_Windows_Security_Credentials
#include "windows.security.credentials.h"
#include "vaultcli.h"
#include "wine/test.h"

static GUID GUID_WEB_VAULT = VAULT_DEFAULT_WEB_VAULT_ID_INIT;
static GUID GUID_WIN_VAULT = VAULT_DEFAULT_WINDOWS_VAULT_ID_INIT;
static GUID GUID_WIN_VAULT_TYPE = VAULT_WINDOWS_VAULT_TYPE_ID_INIT;

static GUID SCHEMA_WEB_PW = VAULT_SCHEMA_WEB_PASSWORD_ID_INIT;
static GUID SCHEMA_NOTE   = VAULT_SCHEMA_SECURE_NOTE_ID_INIT;
static GUID SCHEMA_PICKER = VAULT_SCHEMA_CRED_PICKER_ID_INIT;
static GUID SCHEMA_WIN_PW = VAULT_SCHEMA_WINDOWS_PASSWORD_ID_INIT;
static GUID SCHEMA_WIN_CERT = VAULT_SCHEMA_WINDOWS_CERTIFICATE_ID_INIT;
static GUID SCHEMA_WIN_EXT  = VAULT_SCHEMA_WINDOWS_EXTENDED_ID_INIT;

/* Test-only custom schema GUIDs */
static GUID SCHEMA_CUSTOM_1 =
    { 0x91a1c001, 0x1111, 0x4222, { 0x83, 0x33, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0x01 } };
static GUID SCHEMA_CUSTOM_CS =
    { 0x91a1c002, 0x1111, 0x4222, { 0x83, 0x33, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0x02 } };
static GUID SCHEMA_CUSTOM_TYPES =
    { 0x91a1c003, 0x1111, 0x4222, { 0x83, 0x33, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0x03 } };
static GUID SCHEMA_PERSIST =
    { 0x91a1c004, 0x1111, 0x4222, { 0x83, 0x33, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0x04 } };

static VAULT_ITEM_ELEMENT make_str_elem(VAULT_SCHEMA_ELEMENT_ID id, WCHAR *s)
{
    VAULT_ITEM_ELEMENT e;
    memset(&e, 0, sizeof(e));
    e.SchemaElementId = id;
    e.Type = VaultElementType_String;
    e.Data.String = s;
    return e;
}

/* VC-01: Static & runtime struct sizeof / offsetof ABI verification */
static void test_abi_layouts(void)
{
    /* Arch-invariant 8-byte-aligned element structs */
    ok(sizeof(VAULT_ITEM_DATA) == 24, "sizeof(VAULT_ITEM_DATA) = %Iu\n", sizeof(VAULT_ITEM_DATA));
    ok(offsetof(VAULT_ITEM_DATA, Type) == 0, "VAULT_ITEM_DATA.Type = %Iu\n", offsetof(VAULT_ITEM_DATA, Type));
    ok(offsetof(VAULT_ITEM_DATA, Data) == 8, "VAULT_ITEM_DATA.Data = %Iu\n", offsetof(VAULT_ITEM_DATA, Data));

    ok(sizeof(VAULT_ITEM_ELEMENT) == 32, "sizeof(VAULT_ITEM_ELEMENT) = %Iu\n", sizeof(VAULT_ITEM_ELEMENT));
    ok(offsetof(VAULT_ITEM_ELEMENT, SchemaElementId) == 0, "elem.SchemaElementId = %Iu\n",
       offsetof(VAULT_ITEM_ELEMENT, SchemaElementId));
    ok(offsetof(VAULT_ITEM_ELEMENT, Type) == 8, "elem.Type = %Iu\n", offsetof(VAULT_ITEM_ELEMENT, Type));
    ok(offsetof(VAULT_ITEM_ELEMENT, Data) == 16, "elem.Data = %Iu\n", offsetof(VAULT_ITEM_ELEMENT, Data));

    ok(sizeof(VAULT_ITEM_ELEMENT_SCHEMA) == 16, "sizeof(VAULT_ITEM_ELEMENT_SCHEMA) = %Iu\n",
       sizeof(VAULT_ITEM_ELEMENT_SCHEMA));

#ifdef _WIN64
    ok(sizeof(VAULT_BYTE_BUFFER) == 16, "x64 sizeof(VAULT_BYTE_BUFFER) = %Iu\n", sizeof(VAULT_BYTE_BUFFER));
    ok(sizeof(VAULT_ITEM_ELEMENT_ATTRIBUTE) == 32, "x64 sizeof(ATTR) = %Iu\n", sizeof(VAULT_ITEM_ELEMENT_ATTRIBUTE));
    ok(sizeof(VAULT_ITEM_W) == 80, "x64 sizeof(VAULT_ITEM_W) = %Iu\n", sizeof(VAULT_ITEM_W));
    ok(offsetof(VAULT_ITEM_W, pPackageSid) == 0x30, "x64 pPackageSid = %Ix\n", offsetof(VAULT_ITEM_W, pPackageSid));
    ok(offsetof(VAULT_ITEM_W, LastModified) == 0x38, "x64 LastModified = %Ix\n", offsetof(VAULT_ITEM_W, LastModified));
    ok(offsetof(VAULT_ITEM_W, dwFlags) == 0x40, "x64 dwFlags = %Ix\n", offsetof(VAULT_ITEM_W, dwFlags));
    ok(offsetof(VAULT_ITEM_W, pPropertyElements) == 0x48, "x64 pPropertyElements = %Ix\n",
       offsetof(VAULT_ITEM_W, pPropertyElements));
    ok(sizeof(VAULT_ITEM_TYPE) == 64, "x64 sizeof(VAULT_ITEM_TYPE) = %Iu\n", sizeof(VAULT_ITEM_TYPE));
    ok(sizeof(VAULT_INFORMATION) == 24, "x64 sizeof(VAULT_INFORMATION) = %Iu\n", sizeof(VAULT_INFORMATION));
#else
    ok(sizeof(VAULT_BYTE_BUFFER) == 8, "i386 sizeof(VAULT_BYTE_BUFFER) = %Iu\n", sizeof(VAULT_BYTE_BUFFER));
    ok(sizeof(VAULT_ITEM_ELEMENT_ATTRIBUTE) == 16, "i386 sizeof(ATTR) = %Iu\n", sizeof(VAULT_ITEM_ELEMENT_ATTRIBUTE));
    ok(sizeof(VAULT_ITEM_W) == 56, "i386 sizeof(VAULT_ITEM_W) = %Iu\n", sizeof(VAULT_ITEM_W));
    ok(offsetof(VAULT_ITEM_W, pPackageSid) == 0x20, "i386 pPackageSid = %Ix\n", offsetof(VAULT_ITEM_W, pPackageSid));
    ok(offsetof(VAULT_ITEM_W, LastModified) == 0x24, "i386 LastModified = %Ix\n", offsetof(VAULT_ITEM_W, LastModified));
    ok(offsetof(VAULT_ITEM_W, dwFlags) == 0x2c, "i386 dwFlags = %Ix\n", offsetof(VAULT_ITEM_W, dwFlags));
    ok(offsetof(VAULT_ITEM_W, pPropertyElements) == 0x34, "i386 pPropertyElements = %Ix\n",
       offsetof(VAULT_ITEM_W, pPropertyElements));
    ok(sizeof(VAULT_ITEM_TYPE) == 40, "i386 sizeof(VAULT_ITEM_TYPE) = %Iu\n", sizeof(VAULT_ITEM_TYPE));
    ok(sizeof(VAULT_INFORMATION) == 20, "i386 sizeof(VAULT_INFORMATION) = %Iu\n", sizeof(VAULT_INFORMATION));
#endif
}

/* VC-02: All 24 exports (ordinals 101-124) & apiset resolution */
static void test_exports_and_apiset(void)
{
    static const struct
    {
        WORD ordinal;
        const char *name;
    } named_exports[] =
    {
        { 108, "DllCanUnloadNow" },
        { 109, "DllGetActivationFactory" },
        { 110, "DllGetClassObject" },
        { 111, "VaultAddItem" },
        { 112, "VaultCloseVault" },
        { 113, "VaultCreateItemType" },
        { 114, "VaultDeleteItemType" },
        { 115, "VaultEnumerateItemTypes" },
        { 116, "VaultEnumerateItems" },
        { 117, "VaultEnumerateVaults" },
        { 118, "VaultFindItems" },
        { 119, "VaultFree" },
        { 120, "VaultGetInformation" },
        { 121, "VaultGetItem" },
        { 122, "VaultGetItemType" },
        { 123, "VaultOpenVault" },
        { 124, "VaultRemoveItem" },
    };
    HMODULE hvault, hapiset;
    unsigned int i;
    WORD ord;

    hvault = LoadLibraryA("vaultcli.dll");
    ok(hvault != NULL, "LoadLibrary(vaultcli.dll) failed: %lu\n", GetLastError());
    if (!hvault) return;

    for (ord = 101; ord <= 124; ord++)
    {
        FARPROC p = GetProcAddress(hvault, MAKEINTRESOURCEA(ord));
        ok(p != NULL, "ordinal %u missing\n", ord);
    }

    for (i = 0; i < ARRAY_SIZE(named_exports); i++)
    {
        FARPROC p_name = GetProcAddress(hvault, named_exports[i].name);
        FARPROC p_ord = GetProcAddress(hvault, MAKEINTRESOURCEA(named_exports[i].ordinal));
        ok(p_name != NULL, "missing export %s\n", named_exports[i].name);
        ok(p_name == p_ord, "export %s (%p) != ord %u (%p)\n",
           named_exports[i].name, p_name, named_exports[i].ordinal, p_ord);
    }

    /* API-set ext-ms-win-security-vaultcli-l1-1-1.dll resolution */
    hapiset = LoadLibraryW(L"ext-ms-win-security-vaultcli-l1-1-1.dll");
    ok(hapiset != NULL, "LoadLibrary(ext-ms-win-security-vaultcli-l1-1-1.dll) failed: %lu\n", GetLastError());
    if (hapiset)
    {
        FARPROC p1 = GetProcAddress(hapiset, "VaultOpenVault");
        FARPROC p2 = GetProcAddress(hvault, "VaultOpenVault");
        ok(p1 != NULL && p1 == p2, "apiset VaultOpenVault (%p) != vaultcli (%p)\n", p1, p2);
        FreeLibrary(hapiset);
    }

    /* Exercise ordinal-only stubs 101..107 */
    {
        typedef DWORD (WINAPI *fn101)(DWORD, LPCWSTR, PVOID *);
        typedef DWORD (WINAPI *fn102)(DWORD, PDWORD, PVOID *);
        typedef DWORD (WINAPI *fn103)(DWORD, PVOID);
        typedef DWORD (WINAPI *fn105)(DWORD);
        typedef VOID  (WINAPI *fn106)(PVOID, PVOID);
        typedef DWORD (WINAPI *fn107)(LPCWSTR, PVOID *, PVOID *, PVOID *, GUID *);
        fn101 p101 = (fn101)GetProcAddress(hvault, MAKEINTRESOURCEA(101));
        fn102 p102 = (fn102)GetProcAddress(hvault, MAKEINTRESOURCEA(102));
        fn103 p103 = (fn103)GetProcAddress(hvault, MAKEINTRESOURCEA(103));
        fn103 p104 = (fn103)GetProcAddress(hvault, MAKEINTRESOURCEA(104));
        fn105 p105 = (fn105)GetProcAddress(hvault, MAKEINTRESOURCEA(105));
        fn106 p106 = (fn106)GetProcAddress(hvault, MAKEINTRESOURCEA(106));
        fn107 p107 = (fn107)GetProcAddress(hvault, MAKEINTRESOURCEA(107));
        PVOID outp = NULL, o1 = NULL, o2 = NULL, o3 = NULL;
        DWORD cnt = 0;
        GUID g;

        ok(p101(1, L"x", &outp) == ERROR_INVALID_PARAMETER, "ord101 bad flag\n");
        ok(p101(0, L"x", &outp) == ERROR_NOT_SUPPORTED, "ord101 valid\n");
        ok(p102(0, &cnt, &outp) == ERROR_NOT_SUPPORTED, "ord102 valid\n");
        ok(p103(0, NULL) == ERROR_INVALID_PARAMETER, "ord103 NULL\n");
        ok(p103(0, &cnt) == ERROR_NOT_SUPPORTED, "ord103 valid\n");
        ok(p104(0, &cnt) == ERROR_NOT_SUPPORTED, "ord104 valid\n");
        ok(p105(1) == ERROR_INVALID_PARAMETER, "ord105 bad flag\n");
        ok(p105(0) == ERROR_NOT_SUPPORTED, "ord105 valid\n");
        p106(NULL, NULL);
        ok(p107(NULL, &o1, &o2, &o3, &g) == ERROR_INVALID_PARAMETER, "ord107 NULL\n");
        ok(p107(L"x", &o1, &o2, &o3, &g) == ERROR_NOT_SUPPORTED, "ord107 valid\n");
    }

    FreeLibrary(hvault);
}

/* VC-03, VC-04, VC-05: VaultEnumerateVaults, VaultOpenVault, VaultCloseVault, VaultGetInformation */
static void test_vault_lifecycle_and_info(void)
{
    DWORD count = 0, ret, i;
    LPGUID guids = NULL;
    BOOL found_web = FALSE, found_win = FALSE;
    GUID unknown_guid = { 0xdead0001, 0x1234, 0x4567, { 0x89, 0xab, 0, 1, 2, 3, 4, 5 } };
    HVAULT hweb = NULL, hwin = NULL, stale;
    VAULT_INFORMATION info;

    /* VC-03 */
    ok(VaultEnumerateVaults(1, &count, &guids) == ERROR_INVALID_PARAMETER, "bad flags\n");
    ok(VaultEnumerateVaults(0, NULL, &guids) == ERROR_INVALID_PARAMETER, "NULL count\n");
    ok(VaultEnumerateVaults(0, &count, NULL) == ERROR_INVALID_PARAMETER, "NULL guids\n");

    ret = VaultEnumerateVaults(0, &count, &guids);
    ok(ret == ERROR_SUCCESS, "VaultEnumerateVaults failed: %lu\n", ret);
    ok(count >= 2 && guids != NULL, "expected >=2 vaults, got %lu\n", count);
    for (i = 0; i < count; i++)
    {
        if (IsEqualGUID(&guids[i], &GUID_WEB_VAULT)) found_web = TRUE;
        if (IsEqualGUID(&guids[i], &GUID_WIN_VAULT)) found_win = TRUE;
    }
    ok(found_web, "Web Credentials vault missing\n");
    ok(found_win, "Windows Vault missing\n");
    VaultFree(guids);

    /* VC-04 */
    ret = VaultOpenVault(NULL, 0, &hweb);
    ok(ret == RPC_X_NULL_REF_POINTER || ret == ERROR_INVALID_PARAMETER, "NULL guid: %lu\n", ret);
    ret = VaultOpenVault(&GUID_WEB_VAULT, 0, NULL);
    ok(ret == RPC_X_NULL_REF_POINTER || ret == ERROR_INVALID_PARAMETER, "NULL handle: %lu\n", ret);

    hweb = (HVAULT)0x1234;
    ret = VaultOpenVault(&unknown_guid, 0, &hweb);
    ok(ret == ERROR_NOT_FOUND, "unknown guid returned %lu\n", ret);
    ok(hweb == (HVAULT)0x1234, "unknown guid modified handle\n");
    hweb = NULL;

    ret = VaultOpenVault(&GUID_WEB_VAULT, VAULT_OPEN_NO_UI | 0x00001234, &hweb);
    ok(ret == ERROR_SUCCESS && hweb != NULL, "open web vault failed: %lu\n", ret);

    ret = VaultOpenVault(&GUID_WIN_VAULT, VAULT_OPEN_NO_UI, &hwin);
    ok(ret == ERROR_SUCCESS && hwin != NULL, "open win vault failed: %lu\n", ret);

    /* VC-05: VaultGetInformation */
    memset(&info, 0, sizeof(info));
    info.Type = VaultInformation_Name;
    ret = VaultGetInformation(hweb, 0, &info);
    ok(ret == ERROR_SUCCESS && info.Info.VaultName != NULL &&
       !wcscmp(info.Info.VaultName, L"Web Credentials"), "web name: ret=%lu\n", ret);
    VaultFree(info.Info.VaultName);

    memset(&info, 0, sizeof(info));
    info.Type = VaultInformation_Type;
    ret = VaultGetInformation(hweb, 0, &info);
    ok(ret == ERROR_SUCCESS && !IsEqualGUID(&info.Info.VaultType, &GUID_WIN_VAULT_TYPE),
       "web type: ret=%lu\n", ret);

    memset(&info, 0, sizeof(info));
    info.Type = VaultInformation_Guid;
    ret = VaultGetInformation(hweb, 0, &info);
    ok(ret == ERROR_SUCCESS && IsEqualGUID(&info.Info.VaultGuid, &GUID_WEB_VAULT),
       "web guid: ret=%lu\n", ret);

    memset(&info, 0, sizeof(info));
    info.Type = VaultInformation_Path;
    ret = VaultGetInformation(hweb, 0, &info);
    ok(ret == ERROR_SUCCESS, "web path: ret=%lu\n", ret);
    VaultFree(info.Info.VaultPath);

    /* Windows Vault info */
    memset(&info, 0, sizeof(info));
    info.Type = VaultInformation_Name;
    ret = VaultGetInformation(hwin, 0, &info);
    ok(ret == ERROR_SUCCESS && info.Info.VaultName != NULL &&
       !wcscmp(info.Info.VaultName, L"Windows Vault"), "win name: ret=%lu\n", ret);
    VaultFree(info.Info.VaultName);

    memset(&info, 0, sizeof(info));
    info.Type = VaultInformation_Type;
    ret = VaultGetInformation(hwin, 0, &info);
    ok(ret == ERROR_SUCCESS && IsEqualGUID(&info.Info.VaultType, &GUID_WIN_VAULT_TYPE),
       "win type mismatch: ret=%lu\n", ret);

    /* Invalid Type / Flags */
    info.Type = 0;
    ok(VaultGetInformation(hweb, 0, &info) == ERROR_INVALID_PARAMETER, "Type=0\n");
    info.Type = 5;
    ok(VaultGetInformation(hweb, 0, &info) == ERROR_INVALID_PARAMETER, "Type=5\n");
    info.Type = VaultInformation_Guid;
    ok(VaultGetInformation(hweb, 1, &info) == ERROR_INVALID_PARAMETER, "Flags=1\n");

    /* Close + double close + closed handle check */
    stale = hweb;
    ret = VaultCloseVault(&hweb);
    ok(ret == ERROR_SUCCESS && hweb == NULL, "first close failed: ret=%lu h=%p\n", ret, hweb);
    ok(VaultCloseVault(&hweb) == ERROR_INVALID_HANDLE, "second close on NULL\n");
    ok(VaultCloseVault(&stale) == ERROR_INVALID_HANDLE, "close stale copy\n");
    ok(VaultGetInformation(stale, 0, &info) == ERROR_INVALID_HANDLE, "info on closed handle\n");
    ok(VaultCloseVault(&hwin) == ERROR_SUCCESS && hwin == NULL, "close win vault failed\n");
}

/* VC-06, VC-07, VC-08: Built-in schemas + custom schema create by value (i386 @48 ABI!) */
static void test_schemas(void)
{
    HVAULT hweb = NULL, hwin = NULL;
    PVAULT_ITEM_TYPE schemas = NULL, single = NULL;
    DWORD count = 0, ret;
    GUID unknown = { 0xabcdef01, 0x2222, 0x4333, { 0x84, 0, 1, 2, 3, 4, 5, 6 } };
    VAULT_ITEM_ELEMENT_SCHEMA res = { 1, VaultElementType_String, 0, 0 };
    VAULT_ITEM_ELEMENT_SCHEMA ident = { 2, VaultElementType_String, 0, 0x04 };
    VAULT_ITEM_ELEMENT_SCHEMA auth = { 3, VaultElementType_String, 0, 0 };
    VAULT_ITEM_ELEMENT_SCHEMA props[2] =
    {
        { 100, VaultElementType_UnsignedInt, 0, 0 },
        { 101, VaultElementType_String, 0, 0x08 },
    };
    VAULT_ITEM_TYPE custom;
    volatile DWORD canary_before = 0x11223344, canary_after = 0x55667788;

    ok(VaultOpenVault(&GUID_WEB_VAULT, 0, &hweb) == ERROR_SUCCESS, "open web failed\n");
    ok(VaultOpenVault(&GUID_WIN_VAULT, 0, &hwin) == ERROR_SUCCESS, "open win failed\n");

    /* VC-06: Enumerate schemas on Web, Windows, and System vaults */
    ret = VaultEnumerateItemTypes(NULL, VAULT_SCHEMA_FLAG_SYSTEM, &count, &schemas);
    ok(ret == ERROR_SUCCESS && count >= 3 && schemas != NULL, "enum system: ret=%lu cnt=%lu\n", ret, count);
    VaultFree(schemas);

    ret = VaultEnumerateItemTypes(hweb, 0, &count, &schemas);
    ok(ret == ERROR_SUCCESS && count >= 3 && schemas != NULL, "enum web: ret=%lu cnt=%lu\n", ret, count);
    VaultFree(schemas);

    ret = VaultEnumerateItemTypes(hwin, 0, &count, &schemas);
    ok(ret == ERROR_SUCCESS && count == 3 && schemas != NULL, "enum win: ret=%lu cnt=%lu\n", ret, count);
    VaultFree(schemas);

    /* VaultGetItemType for all 6 built-in schemas */
    ok(VaultGetItemType(hweb, &SCHEMA_WEB_PW, 0, &single) == ERROR_SUCCESS, "get web pw\n");
    ok(!wcscmp(single->FriendlyName, L"Windows Web Password Credential"), "web pw name\n");
    ok(single->Resource && single->Resource->Type == VaultElementType_String, "web pw res\n");
    ok(single->Identity && single->Identity->Type == VaultElementType_String && single->Identity->Flags == 0x04, "web pw ident\n");
    ok(single->Authenticator && single->Authenticator->Type == VaultElementType_String, "web pw auth\n");
    ok(single->PropertiesCount == 7 && single->Properties != NULL, "web pw props=%lu\n", single->PropertiesCount);
    VaultFree(single);

    ok(VaultGetItemType(hweb, &SCHEMA_NOTE, 0, &single) == ERROR_SUCCESS, "get secure note\n");
    ok(!wcscmp(single->FriendlyName, L"Windows Secure Note"), "note name\n");
    ok(single->Resource == NULL, "note should have NULL Resource\n");
    ok(single->PropertiesCount == 0, "note props=%lu\n", single->PropertiesCount);
    VaultFree(single);

    ok(VaultGetItemType(hweb, &SCHEMA_PICKER, 0, &single) == ERROR_SUCCESS, "get picker\n");
    ok(!wcscmp(single->FriendlyName, L"Windows Credential Picker Protector"), "picker name\n");
    ok(single->Resource != NULL && single->PropertiesCount == 0, "picker fields\n");
    VaultFree(single);

    ok(VaultGetItemType(hwin, &SCHEMA_WIN_PW, 0, &single) == ERROR_SUCCESS, "get win pw\n");
    ok(!wcscmp(single->FriendlyName, L"Windows Password"), "win pw name\n");
    ok(single->Authenticator && single->Authenticator->Type == VaultElementType_ByteArray, "win pw auth type\n");
    ok(single->PropertiesCount == 67 && single->Properties[0].SchemaElementId == 100 &&
       single->Properties[0].Type == VaultElementType_UnsignedInt &&
       single->Properties[3].Type == VaultElementType_Attribute, "win pw props=%lu\n", single->PropertiesCount);
    VaultFree(single);

    ok(VaultGetItemType(hwin, &SCHEMA_WIN_CERT, 0, &single) == ERROR_SUCCESS, "get win cert\n");
    ok(!wcscmp(single->FriendlyName, L"Windows Certificate") && single->PropertiesCount == 67, "win cert\n");
    VaultFree(single);

    ok(VaultGetItemType(hwin, &SCHEMA_WIN_EXT, 0, &single) == ERROR_SUCCESS, "get win ext\n");
    ok(!wcscmp(single->FriendlyName, L"Windows Extended") && single->PropertiesCount == 67, "win ext\n");
    VaultFree(single);

    ok(VaultGetItemType(hweb, &unknown, 0, &single) == ERROR_NOT_FOUND, "unknown schema\n");

    /* VC-07: VaultCreateItemType by value (tests i386 @48 stack discipline & x64 hidden ptr!) */
    VaultDeleteItemType(hweb, &SCHEMA_CUSTOM_1, 0); /* clean any leftover */

    memset(&custom, 0, sizeof(custom));
    custom.SchemaId = SCHEMA_CUSTOM_1;
    custom.FriendlyName = (PWSTR)L"Custom Test Schema";
    custom.Resource = &res;
    custom.Identity = &ident;
    custom.Authenticator = &auth;
    custom.PropertiesCount = 2;
    custom.Properties = props;

    ret = VaultCreateItemType(hweb, custom, 0);
    ok(ret == ERROR_SUCCESS, "VaultCreateItemType failed: %lu\n", ret);
    ok(canary_before == 0x11223344 && canary_after == 0x55667788, "stack corruption after VaultCreateItemType!\n");

    /* Duplicate create -> ERROR_ALREADY_EXISTS */
    ok(VaultCreateItemType(hweb, custom, 0) == ERROR_ALREADY_EXISTS, "duplicate create\n");

    /* Verify retrieval */
    single = NULL;
    ret = VaultGetItemType(hweb, &SCHEMA_CUSTOM_1, 0, &single);
    ok(ret == ERROR_SUCCESS && single != NULL, "get custom schema: %lu\n", ret);
    if (single)
    {
        ok(IsEqualGUID(&single->SchemaId, &SCHEMA_CUSTOM_1), "custom guid\n");
        ok(!wcscmp(single->FriendlyName, L"Custom Test Schema"), "custom name\n");
        ok(single->PropertiesCount == 2 && single->Properties[0].SchemaElementId == 100 &&
           single->Properties[1].SchemaElementId == 101, "custom props\n");
        VaultFree(single);
    }

    /* Delete built-in schema -> ERROR_NOT_SUPPORTED */
    ok(VaultDeleteItemType(hweb, &SCHEMA_WEB_PW, 0) == ERROR_NOT_SUPPORTED, "delete built-in web pw\n");
    ok(VaultDeleteItemType(hwin, &SCHEMA_WIN_PW, 0) == ERROR_NOT_SUPPORTED, "delete built-in win pw\n");

    /* Delete custom schema -> 0; re-delete -> ERROR_NOT_FOUND */
    ok(VaultDeleteItemType(hweb, &SCHEMA_CUSTOM_1, 0) == ERROR_SUCCESS, "delete custom schema\n");
    ok(VaultDeleteItemType(hweb, &SCHEMA_CUSTOM_1, 0) == ERROR_NOT_FOUND, "re-delete custom schema\n");

    /* VC-08: Validation errors */
    {
        VAULT_ITEM_TYPE bad = custom;
        VAULT_ITEM_ELEMENT_SCHEMA bad_auth = { 3, VaultElementType_String, 0, 0x04 };
        VAULT_ITEM_ELEMENT_SCHEMA bad_prop_id = { 99, VaultElementType_String, 0, 0 };
        VAULT_ITEM_ELEMENT_SCHEMA bad_prop_hi = { 10001, VaultElementType_String, 0, 0 };
        VAULT_ITEM_ELEMENT_SCHEMA bad_type_ts = { 2, VaultElementType_TimeStamp, 0, 0 };
        VAULT_ITEM_ELEMENT_SCHEMA bad_type_sid = { 2, VaultElementType_Sid, 0, 0 };

        bad = custom; bad.Identity = NULL;
        ok(VaultCreateItemType(hweb, bad, 0) == ERROR_INVALID_PARAMETER, "NULL identity\n");

        bad = custom; bad.Authenticator = NULL;
        ok(VaultCreateItemType(hweb, bad, 0) == ERROR_INVALID_PARAMETER, "NULL auth\n");

        bad = custom; bad.Authenticator = &bad_auth;
        ok(VaultCreateItemType(hweb, bad, 0) == ERROR_INVALID_PARAMETER, "auth flags != 0\n");

        bad = custom; bad.PropertiesCount = 1; bad.Properties = &bad_prop_id;
        ok(VaultCreateItemType(hweb, bad, 0) == ERROR_INVALID_PARAMETER, "prop id 99\n");

        bad = custom; bad.PropertiesCount = 1; bad.Properties = &bad_prop_hi;
        ok(VaultCreateItemType(hweb, bad, 0) == ERROR_INVALID_PARAMETER, "prop id 10001\n");

        bad = custom; bad.Identity = &bad_type_ts;
        ok(VaultCreateItemType(hweb, bad, 0) == ERROR_INVALID_PARAMETER, "type TimeStamp\n");

        bad = custom; bad.Identity = &bad_type_sid;
        ok(VaultCreateItemType(hweb, bad, 0) == ERROR_INVALID_PARAMETER, "type Sid\n");

        ok(VaultCreateItemType(hwin, custom, 0) == ERROR_NOT_SUPPORTED, "create on Windows Vault\n");
        ok(VaultCreateItemType(hwin, custom, VAULT_SCHEMA_FLAG_SYSTEM) == ERROR_NOT_SUPPORTED,
           "create on Windows Vault with SYSTEM flag\n");

        bad = custom; bad.PropertiesCount = 9902; bad.Properties = props;
        ok(VaultCreateItemType(hweb, bad, 0) == ERROR_INVALID_PARAMETER, "excessive PropertiesCount\n");
    }

    VaultCloseVault(&hweb);
    VaultCloseVault(&hwin);
}

/* VC-09..VC-14: CRUD, GetItem quirks, case-insensitivity, upsert, validation, Enumerate, Find */
static void test_items_crud_and_query(void)
{
    HVAULT hweb = NULL;
    VAULT_ITEM_W item;
    PVAULT_ITEM_W got = NULL, items = NULL;
    VAULT_ITEM_ELEMENT res, ident, auth, prop;
    BYTE prop_bytes[4] = { 0xde, 0xad, 0xbe, 0xef };
    DWORD count = 0, ret, i;

    ok(VaultOpenVault(&GUID_WEB_VAULT, 0, &hweb) == ERROR_SUCCESS, "open web failed\n");

    /* VC-13a: Enumerate empty vault -> ERROR_SUCCESS (0), count=0, items=NULL */
    ret = VaultEnumerateItems(hweb, VAULT_ENUMERATE_ALL_ITEMS, &count, (PVOID *)&items);
    ok(ret == ERROR_SUCCESS, "enum empty failed: %lu\n", ret);
    if (count > 0 && items)
    {
        /* Clean up any pre-existing items if prefix was reused */
        for (i = 0; i < count; i++)
            VaultRemoveItem(hweb, &items[i].SchemaId, items[i].pResourceElement,
                            items[i].pIdentityElement, items[i].pPackageSid, 0);
        VaultFree(items);
        items = NULL;
        ret = VaultEnumerateItems(hweb, VAULT_ENUMERATE_ALL_ITEMS, &count, (PVOID *)&items);
    }
    ok(ret == ERROR_SUCCESS && count == 0 && items == NULL,
       "empty vault enum: ret=%lu cnt=%lu ptr=%p\n", ret, count, items);

    /* VC-09: Add -> Get -> Remove on Web Vault with custom property 100 */
    res = make_str_elem(1, (WCHAR *)L"https://Example.COM/login");
    ident = make_str_elem(2, (WCHAR *)L"Alice");
    auth = make_str_elem(3, (WCHAR *)L"SecretPass123!");
    memset(&prop, 0, sizeof(prop));
    prop.SchemaElementId = 100;
    prop.Type = VaultElementType_ByteArray;
    prop.Data.ByteArray.Length = sizeof(prop_bytes);
    prop.Data.ByteArray.Value = prop_bytes;

    memset(&item, 0, sizeof(item));
    item.SchemaId = SCHEMA_WEB_PW;
    item.pszCredentialFriendlyName = (PWSTR)L"Example Login";
    item.pResourceElement = &res;
    item.pIdentityElement = &ident;
    item.pAuthenticatorElement = &auth;
    item.dwPropertiesCount = 1;
    item.pPropertyElements = &prop;

    ret = VaultAddItem(hweb, &item, NULL, NULL, 0);
    ok(ret == ERROR_SUCCESS, "VaultAddItem failed: %lu\n", ret);

    /* VC-10: VaultGetItem quirks (*Item != NULL rejected immediately) */
    got = (PVAULT_ITEM_W)0xdeadbeef;
    ok(VaultGetItem(hweb, &SCHEMA_WEB_PW, &res, &ident, NULL, NULL, 0, &got) == ERROR_INVALID_PARAMETER,
       "non-NULL *Item should fail\n");
    ok(VaultGetItem(hweb, &SCHEMA_WEB_PW, &res, &ident, NULL, NULL, 0, NULL) == ERROR_INVALID_PARAMETER,
       "NULL Item ptr should fail\n");
    got = NULL;
    ok(VaultGetItem(hweb, &SCHEMA_WEB_PW, &res, &ident, NULL, NULL, 1, &got) == ERROR_INVALID_PARAMETER,
       "Flags != 0 should fail\n");

    /* VC-11a: Case-insensitive Get preserves original stored casing */
    {
        VAULT_ITEM_ELEMENT qres = make_str_elem(1, (WCHAR *)L"HTTPS://example.com/LOGIN");
        VAULT_ITEM_ELEMENT qid  = make_str_elem(2, (WCHAR *)L"alice");
        got = NULL;
        ret = VaultGetItem(hweb, &SCHEMA_WEB_PW, &qres, &qid, NULL, NULL, 0, &got);
        ok(ret == ERROR_SUCCESS && got != NULL, "case-insensitive Get failed: %lu\n", ret);
        if (got)
        {
            ok(got->LastModified.dwLowDateTime || got->LastModified.dwHighDateTime, "LastModified == 0\n");
            ok(got->pszCredentialFriendlyName && !wcscmp(got->pszCredentialFriendlyName, L"Example Login"),
               "FriendlyName mismatch\n");
            ok(got->pResourceElement && !wcscmp(got->pResourceElement->Data.String, L"https://Example.COM/login"),
               "original Resource casing not preserved\n");
            ok(got->pIdentityElement && !wcscmp(got->pIdentityElement->Data.String, L"Alice"),
               "original Identity casing not preserved\n");
            ok(got->pAuthenticatorElement && !wcscmp(got->pAuthenticatorElement->Data.String, L"SecretPass123!"),
               "Authenticator mismatch\n");
            ok(got->dwPropertiesCount == 1 && got->pPropertyElements[0].SchemaElementId == 100 &&
               got->pPropertyElements[0].Data.ByteArray.Length == 4 &&
               !memcmp(got->pPropertyElements[0].Data.ByteArray.Value, prop_bytes, 4),
               "property 100 mismatch\n");
            VaultFree(got);
        }
    }

    /* VC-11b: Upsert overwrites secret */
    auth = make_str_elem(3, (WCHAR *)L"UpdatedPass456!");
    item.pAuthenticatorElement = &auth;
    ok(VaultAddItem(hweb, &item, NULL, NULL, 0) == ERROR_SUCCESS, "upsert Add failed\n");
    got = NULL;
    ok(VaultGetItem(hweb, &SCHEMA_WEB_PW, &res, &ident, NULL, NULL, 0, &got) == ERROR_SUCCESS, "get after upsert\n");
    ok(!wcscmp(got->pAuthenticatorElement->Data.String, L"UpdatedPass456!"), "upserted secret mismatch\n");
    VaultFree(got);

    /* VC-12: VaultAddItem validation & VAULT_ADD_UPDATE_NO_AUTHENTICATOR */
    ok(VaultAddItem(hweb, &item, (PVOID)1, NULL, 0) == ERROR_INVALID_PARAMETER, "UsageData != NULL\n");
    ok(VaultAddItem(hweb, &item, NULL, NULL, 0x02) == ERROR_INVALID_PARAMETER, "invalid Flags 0x02\n");
    item.dwFlags = 0x100;
    ok(VaultAddItem(hweb, &item, NULL, NULL, 0) == ERROR_INVALID_PARAMETER, "invalid Item.dwFlags 0x100\n");
    item.dwFlags = 0;

    item.dwPropertiesCount = 0x80000001;
    ok(VaultAddItem(hweb, &item, NULL, NULL, 0) == ERROR_INVALID_PARAMETER, "overflow dwPropertiesCount\n");
    item.dwPropertiesCount = 1;

    /* VAULT_ADD_UPDATE_NO_AUTHENTICATOR with non-NULL auth fails */
    ok(VaultAddItem(hweb, &item, NULL, NULL, VAULT_ADD_UPDATE_NO_AUTHENTICATOR) == ERROR_INVALID_PARAMETER,
       "UPDATE_NO_AUTH with non-NULL auth\n");

    /* VAULT_ADD_UPDATE_NO_AUTHENTICATOR with NULL auth preserves secret & updates FriendlyName */
    item.pAuthenticatorElement = NULL;
    item.pszCredentialFriendlyName = (PWSTR)L"Renamed Login";
    ok(VaultAddItem(hweb, &item, NULL, NULL, VAULT_ADD_UPDATE_NO_AUTHENTICATOR) == ERROR_SUCCESS,
       "UPDATE_NO_AUTH valid\n");
    got = NULL;
    ok(VaultGetItem(hweb, &SCHEMA_WEB_PW, &res, &ident, NULL, NULL, 0, &got) == ERROR_SUCCESS, "get after update\n");
    ok(!wcscmp(got->pszCredentialFriendlyName, L"Renamed Login"), "FriendlyName not updated\n");
    ok(!wcscmp(got->pAuthenticatorElement->Data.String, L"UpdatedPass456!"), "secret not preserved\n");
    VaultFree(got);

    /* Secure Note requires Resource == NULL */
    {
        VAULT_ITEM_W note;
        VAULT_ITEM_ELEMENT nid = make_str_elem(2, (WCHAR *)L"Note-1");
        VAULT_ITEM_ELEMENT na  = make_str_elem(3, (WCHAR *)L"Private Note Body");
        memset(&note, 0, sizeof(note));
        note.SchemaId = SCHEMA_NOTE;
        note.pResourceElement = &res;
        note.pIdentityElement = &nid;
        note.pAuthenticatorElement = &na;
        ok(VaultAddItem(hweb, &note, NULL, NULL, 0) == ERROR_INVALID_PARAMETER, "note with Resource\n");

        note.pResourceElement = NULL;
        ok(VaultAddItem(hweb, &note, NULL, NULL, 0) == ERROR_SUCCESS, "note with NULL Resource\n");
        got = NULL;
        ok(VaultGetItem(hweb, &SCHEMA_NOTE, NULL, &nid, NULL, NULL, 0, &got) == ERROR_SUCCESS, "get note\n");
        ok(got->pResourceElement == NULL && !wcscmp(got->pAuthenticatorElement->Data.String, L"Private Note Body"),
           "note content mismatch\n");
        VaultFree(got);
        ok(VaultRemoveItem(hweb, &SCHEMA_NOTE, NULL, &nid, NULL, 0) == ERROR_SUCCESS, "remove note\n");
    }

    /* VC-13b: Hidden item & authenticator redaction on Enumerate */
    {
        VAULT_ITEM_W hidden;
        VAULT_ITEM_ELEMENT hres = make_str_elem(1, (WCHAR *)L"https://hidden.example/");
        VAULT_ITEM_ELEMENT hid  = make_str_elem(2, (WCHAR *)L"HiddenUser");
        VAULT_ITEM_ELEMENT ha   = make_str_elem(3, (WCHAR *)L"HiddenSecret");
        memset(&hidden, 0, sizeof(hidden));
        hidden.SchemaId = SCHEMA_WEB_PW;
        hidden.pResourceElement = &hres;
        hidden.pIdentityElement = &hid;
        hidden.pAuthenticatorElement = &ha;
        hidden.dwFlags = VAULT_ITEM_FLAG_HIDDEN;
        ok(VaultAddItem(hweb, &hidden, NULL, NULL, 0) == ERROR_SUCCESS, "add hidden item\n");

        ok(VaultEnumerateItems(hweb, 0x01, &count, (PVOID *)&items) == ERROR_INVALID_PARAMETER,
           "invalid enum flag 0x01\n");

        count = 0; items = NULL;
        ret = VaultEnumerateItems(hweb, 0, &count, (PVOID *)&items);
        ok(ret == ERROR_SUCCESS && count == 1 && items != NULL, "enum non-hidden: ret=%lu cnt=%lu\n", ret, count);
        if (items)
        {
            ok(items[0].pAuthenticatorElement == NULL, "EnumerateItems leaked authenticator!\n");
            VaultFree(items);
        }

        count = 0; items = NULL;
        ret = VaultEnumerateItems(hweb, VAULT_ENUMERATE_ALL_ITEMS, &count, (PVOID *)&items);
        ok(ret == ERROR_SUCCESS && count == 2 && items != NULL, "enum all: ret=%lu cnt=%lu\n", ret, count);
        if (items)
        {
            for (i = 0; i < count; i++)
                ok(items[i].pAuthenticatorElement == NULL, "EnumerateItems(ALL) leaked authenticator!\n");
            VaultFree(items);
        }

        /* VC-14: VaultFindItems */
        {
            VAULT_ITEM_ELEMENT qres = make_str_elem(1, (WCHAR *)L"HTTPS://EXAMPLE.COM/login");
            VAULT_ITEM_ELEMENT qmiss = make_str_elem(1, (WCHAR *)L"https://no-such-site.example/");
            VAULT_ITEM_ELEMENT qbad_auth = make_str_elem(3, (WCHAR *)L"UpdatedPass456!");
            VAULT_ITEM_ELEMENT qbad_type;

            count = 0; items = NULL;
            ret = VaultFindItems(hweb, &SCHEMA_WEB_PW, &qres, NULL, 0, &count, (PVOID *)&items);
            ok(ret == ERROR_SUCCESS && count == 1 && items != NULL, "Find hit: ret=%lu cnt=%lu\n", ret, count);
            if (items)
            {
                ok(items[0].pAuthenticatorElement == NULL, "FindItems leaked authenticator!\n");
                VaultFree(items);
            }

            /* Zero hits -> ERROR_NOT_FOUND (1168)! */
            count = 99; items = (PVAULT_ITEM_W)0xdeadbeef;
            ret = VaultFindItems(hweb, &SCHEMA_WEB_PW, &qmiss, NULL, 0, &count, (PVOID *)&items);
            ok(ret == ERROR_NOT_FOUND && count == 0 && items == NULL,
               "Find zero hits: ret=%lu cnt=%lu ptr=%p\n", ret, count, items);

            ok(VaultFindItems(hweb, &SCHEMA_WEB_PW, &qbad_auth, NULL, 0, &count, (PVOID *)&items) == ERROR_INVALID_PARAMETER,
               "Find by authenticator should fail\n");

            memset(&qbad_type, 0, sizeof(qbad_type));
            qbad_type.SchemaElementId = 1;
            qbad_type.Type = VaultElementType_Int;
            ok(VaultFindItems(hweb, &SCHEMA_WEB_PW, &qbad_type, NULL, 0, &count, (PVOID *)&items) == ERROR_INVALID_PARAMETER,
               "Find wrong element type\n");
            ok(VaultFindItems(hweb, &SCHEMA_WEB_PW, &qres, NULL, 0x01, &count, (PVOID *)&items) == ERROR_INVALID_PARAMETER,
               "Find invalid flags\n");
        }

        ok(VaultRemoveItem(hweb, &SCHEMA_WEB_PW, &hres, &hid, NULL, 0) == ERROR_SUCCESS, "remove hidden\n");
    }

    /* Remove primary item + verify second Get & Remove return ERROR_NOT_FOUND */
    ok(VaultRemoveItem(hweb, &SCHEMA_WEB_PW, &res, &ident, NULL, 0) == ERROR_SUCCESS, "remove item\n");
    got = NULL;
    ok(VaultGetItem(hweb, &SCHEMA_WEB_PW, &res, &ident, NULL, NULL, 0, &got) == ERROR_NOT_FOUND, "get removed\n");
    ok(VaultRemoveItem(hweb, &SCHEMA_WEB_PW, &res, &ident, NULL, 0) == ERROR_NOT_FOUND, "re-remove\n");

    /* VC-11c: Case-sensitive custom schema (Flags = 0x10) */
    {
        VAULT_ITEM_ELEMENT_SCHEMA cs_ident = { 2, VaultElementType_String, 0, VAULT_ELEMENT_FLAG_CASE_SENSITIVE };
        VAULT_ITEM_ELEMENT_SCHEMA cs_auth  = { 3, VaultElementType_String, 0, 0 };
        VAULT_ITEM_TYPE cs_schema;
        VAULT_ITEM_W it1, it2;
        VAULT_ITEM_ELEMENT id_u = make_str_elem(2, (WCHAR *)L"Alice");
        VAULT_ITEM_ELEMENT id_l = make_str_elem(2, (WCHAR *)L"alice");
        VAULT_ITEM_ELEMENT a1 = make_str_elem(3, (WCHAR *)L"PassUpper");
        VAULT_ITEM_ELEMENT a2 = make_str_elem(3, (WCHAR *)L"PassLower");

        VaultDeleteItemType(hweb, &SCHEMA_CUSTOM_CS, 0);
        memset(&cs_schema, 0, sizeof(cs_schema));
        cs_schema.SchemaId = SCHEMA_CUSTOM_CS;
        cs_schema.FriendlyName = (PWSTR)L"Case Sensitive Schema";
        cs_schema.Identity = &cs_ident;
        cs_schema.Authenticator = &cs_auth;
        ok(VaultCreateItemType(hweb, cs_schema, 0) == ERROR_SUCCESS, "create CS schema\n");

        memset(&it1, 0, sizeof(it1));
        it1.SchemaId = SCHEMA_CUSTOM_CS;
        it1.pIdentityElement = &id_u;
        it1.pAuthenticatorElement = &a1;
        ok(VaultAddItem(hweb, &it1, NULL, NULL, 0) == ERROR_SUCCESS, "add Alice\n");

        memset(&it2, 0, sizeof(it2));
        it2.SchemaId = SCHEMA_CUSTOM_CS;
        it2.pIdentityElement = &id_l;
        it2.pAuthenticatorElement = &a2;
        ok(VaultAddItem(hweb, &it2, NULL, NULL, 0) == ERROR_SUCCESS, "add alice\n");

        got = NULL;
        ok(VaultGetItem(hweb, &SCHEMA_CUSTOM_CS, NULL, &id_u, NULL, NULL, 0, &got) == ERROR_SUCCESS, "get Alice\n");
        ok(!wcscmp(got->pAuthenticatorElement->Data.String, L"PassUpper"), "Alice secret\n");
        VaultFree(got);

        got = NULL;
        ok(VaultGetItem(hweb, &SCHEMA_CUSTOM_CS, NULL, &id_l, NULL, NULL, 0, &got) == ERROR_SUCCESS, "get alice\n");
        ok(!wcscmp(got->pAuthenticatorElement->Data.String, L"PassLower"), "alice secret\n");
        VaultFree(got);

        ok(VaultRemoveItem(hweb, &SCHEMA_CUSTOM_CS, NULL, &id_u, NULL, 0) == ERROR_SUCCESS, "rem Alice\n");
        ok(VaultRemoveItem(hweb, &SCHEMA_CUSTOM_CS, NULL, &id_l, NULL, 0) == ERROR_SUCCESS, "rem alice\n");
        ok(VaultDeleteItemType(hweb, &SCHEMA_CUSTOM_CS, 0) == ERROR_SUCCESS, "del CS schema\n");
    }

    VaultCloseVault(&hweb);
}

/* VC-15: All 11 element types + PackageSid round-trip */
static void test_all_element_types(void)
{
    HVAULT hweb = NULL;
    VAULT_ITEM_ELEMENT_SCHEMA res_s = { 1, VaultElementType_Guid, 0, 0 };
    VAULT_ITEM_ELEMENT_SCHEMA id_s  = { 2, VaultElementType_String, 0, 0 };
    VAULT_ITEM_ELEMENT_SCHEMA au_s  = { 3, VaultElementType_ProtectedArray, 0, 0 };
    VAULT_ITEM_ELEMENT_SCHEMA ps[8] =
    {
        { 100, VaultElementType_Boolean, 0, 0 },
        { 101, VaultElementType_Short, 0, 0 },
        { 102, VaultElementType_UnsignedShort, 0, 0 },
        { 103, VaultElementType_Int, 0, 0 },
        { 104, VaultElementType_UnsignedInt, 0, 0 },
        { 105, VaultElementType_Double, 0, 0 },
        { 106, VaultElementType_ByteArray, 0, 0 },
        { 107, VaultElementType_Attribute, 0, 0 },
    };
    VAULT_ITEM_TYPE schema;
    VAULT_ITEM_W item;
    VAULT_ITEM_ELEMENT res, ident, auth, psid, props[8];
    BYTE sid_bytes[12] = { 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 };
    BYTE prot_bytes[5] = { 1, 2, 3, 4, 5 };
    BYTE ba_bytes[3]   = { 0xaa, 0xbb, 0xcc };
    BYTE attr_bytes[4] = { 0x10, 0x20, 0x30, 0x40 };
    VAULT_ITEM_ELEMENT_ATTRIBUTE attr;
    GUID res_guid = { 0x11223344, 0x5566, 0x7788, { 1, 2, 3, 4, 5, 6, 7, 8 } };
    PVAULT_ITEM_W got = NULL, found = NULL;
    DWORD fcnt = 0;

    ok(VaultOpenVault(&GUID_WEB_VAULT, 0, &hweb) == ERROR_SUCCESS, "open web\n");
    VaultDeleteItemType(hweb, &SCHEMA_CUSTOM_TYPES, 0);

    memset(&schema, 0, sizeof(schema));
    schema.SchemaId = SCHEMA_CUSTOM_TYPES;
    schema.FriendlyName = (PWSTR)L"All Element Types Schema";
    schema.Resource = &res_s;
    schema.Identity = &id_s;
    schema.Authenticator = &au_s;
    schema.PropertiesCount = ARRAY_SIZE(ps);
    schema.Properties = ps;
    ok(VaultCreateItemType(hweb, schema, 0) == ERROR_SUCCESS, "create types schema\n");

    memset(&res, 0, sizeof(res));
    res.SchemaElementId = 1; res.Type = VaultElementType_Guid; res.Data.Guid = res_guid;
    ident = make_str_elem(2, (WCHAR *)L"AllTypesUser");
    memset(&auth, 0, sizeof(auth));
    auth.SchemaElementId = 3; auth.Type = VaultElementType_ProtectedArray;
    auth.Data.ProtectedArray.Length = sizeof(prot_bytes);
    auth.Data.ProtectedArray.Value = prot_bytes;
    memset(&psid, 0, sizeof(psid));
    psid.SchemaElementId = 5; psid.Type = VaultElementType_Sid; psid.Data.Sid = sid_bytes;

    memset(props, 0, sizeof(props));
    props[0].SchemaElementId = 100; props[0].Type = VaultElementType_Boolean;       props[0].Data.Boolean = TRUE;
    props[1].SchemaElementId = 101; props[1].Type = VaultElementType_Short;         props[1].Data.Short = -12345;
    props[2].SchemaElementId = 102; props[2].Type = VaultElementType_UnsignedShort; props[2].Data.UnsignedShort = 54321;
    props[3].SchemaElementId = 103; props[3].Type = VaultElementType_Int;           props[3].Data.Int = -123456789;
    props[4].SchemaElementId = 104; props[4].Type = VaultElementType_UnsignedInt;   props[4].Data.UnsignedInt = 0xfedcba98;
    props[5].SchemaElementId = 105; props[5].Type = VaultElementType_Double;        props[5].Data.Double = 3.14159265358979;
    props[6].SchemaElementId = 106; props[6].Type = VaultElementType_ByteArray;
    props[6].Data.ByteArray.Length = sizeof(ba_bytes); props[6].Data.ByteArray.Value = ba_bytes;
    attr.Name = (PWSTR)L"CustomAttr";
    attr.Flags = 0x42;
    attr.Data.Length = sizeof(attr_bytes);
    attr.Data.Value = attr_bytes;
    props[7].SchemaElementId = 107; props[7].Type = VaultElementType_Attribute;     props[7].Data.Attribute = &attr;

    memset(&item, 0, sizeof(item));
    item.SchemaId = SCHEMA_CUSTOM_TYPES;
    item.pResourceElement = &res;
    item.pIdentityElement = &ident;
    item.pAuthenticatorElement = &auth;
    item.pPackageSid = &psid;
    item.dwPropertiesCount = ARRAY_SIZE(props);
    item.pPropertyElements = props;

    ok(VaultAddItem(hweb, &item, NULL, NULL, 0) == ERROR_SUCCESS, "add all-types item\n");

    got = NULL;
    ok(VaultGetItem(hweb, &SCHEMA_CUSTOM_TYPES, &res, &ident, &psid, NULL, 0, &got) == ERROR_SUCCESS,
       "get all-types item\n");
    if (got)
    {
        ok((got->dwFlags & VAULT_ITEM_FLAG_HAS_PACKAGE_SID) != 0, "HAS_PACKAGE_SID flag missing\n");
        ok(got->pPackageSid && got->pPackageSid->Type == VaultElementType_Sid &&
           EqualSid(got->pPackageSid->Data.Sid, sid_bytes), "PackageSid mismatch\n");
        ok(IsEqualGUID(&got->pResourceElement->Data.Guid, &res_guid), "Guid mismatch\n");
        ok(got->pAuthenticatorElement->Data.ProtectedArray.Length == sizeof(prot_bytes) &&
           !memcmp(got->pAuthenticatorElement->Data.ProtectedArray.Value, prot_bytes, sizeof(prot_bytes)),
           "ProtectedArray mismatch\n");
        ok(got->dwPropertiesCount == 8, "props count %lu\n", got->dwPropertiesCount);
        ok(got->pPropertyElements[0].Data.Boolean == TRUE, "Boolean\n");
        ok(got->pPropertyElements[1].Data.Short == -12345, "Short\n");
        ok(got->pPropertyElements[2].Data.UnsignedShort == 54321, "UnsignedShort\n");
        ok(got->pPropertyElements[3].Data.Int == -123456789, "Int\n");
        ok(got->pPropertyElements[4].Data.UnsignedInt == 0xfedcba98, "UnsignedInt\n");
        ok(got->pPropertyElements[5].Data.Double == 3.14159265358979, "Double\n");
        ok(got->pPropertyElements[6].Data.ByteArray.Length == 3 &&
           !memcmp(got->pPropertyElements[6].Data.ByteArray.Value, ba_bytes, 3), "ByteArray\n");
        ok(got->pPropertyElements[7].Data.Attribute &&
           !wcscmp(got->pPropertyElements[7].Data.Attribute->Name, L"CustomAttr") &&
           got->pPropertyElements[7].Data.Attribute->Flags == 0x42 &&
           got->pPropertyElements[7].Data.Attribute->Data.Length == 4 &&
           !memcmp(got->pPropertyElements[7].Data.Attribute->Data.Value, attr_bytes, 4), "Attribute\n");
        VaultFree(got);
    }

    /* Find by Double property 105 */
    ok(VaultFindItems(hweb, &SCHEMA_CUSTOM_TYPES, &props[5], NULL, 0, &fcnt, (PVOID *)&found) == ERROR_SUCCESS,
       "Find by Double failed\n");
    ok(fcnt == 1 && found && found[0].pAuthenticatorElement == NULL, "Find Double result\n");
    VaultFree(found);

    ok(VaultRemoveItem(hweb, &SCHEMA_CUSTOM_TYPES, &res, &ident, &psid, 0) == ERROR_SUCCESS, "rem all-types\n");
    ok(VaultDeleteItemType(hweb, &SCHEMA_CUSTOM_TYPES, 0) == ERROR_SUCCESS, "del types schema\n");
    VaultCloseVault(&hweb);
}

/* VC-16: Windows Vault CRUD + PackageSid rejection */
static void test_windows_vault(void)
{
    HVAULT hwin = NULL;
    VAULT_ITEM_W item;
    VAULT_ITEM_ELEMENT res, ident, auth, psid, props[4];
    VAULT_ITEM_ELEMENT_ATTRIBUTE attr;
    BYTE pw_bytes[] = { 'w', 0, 'i', 0, 'n', 0, 'p', 0, 'w', 0 };
    BYTE attr_data[] = { 1, 2, 3 };
    BYTE sid_bytes[12] = { 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 };
    PVAULT_ITEM_W got = NULL;

    ok(VaultOpenVault(&GUID_WIN_VAULT, 0, &hwin) == ERROR_SUCCESS, "open win vault\n");

    res = make_str_elem(1, (WCHAR *)L"server.corp.local");
    ident = make_str_elem(2, (WCHAR *)L"CORP\\jdoe");
    memset(&auth, 0, sizeof(auth));
    auth.SchemaElementId = 3;
    auth.Type = VaultElementType_ByteArray;
    auth.Data.ByteArray.Length = sizeof(pw_bytes);
    auth.Data.ByteArray.Value = pw_bytes;

    memset(props, 0, sizeof(props));
    props[0].SchemaElementId = 100; props[0].Type = VaultElementType_UnsignedInt; props[0].Data.UnsignedInt = 2;
    props[1] = make_str_elem(101, (WCHAR *)L"Domain Comment");
    props[2] = make_str_elem(102, (WCHAR *)L"AliasTarget");
    attr.Name = (PWSTR)L"WinAttr"; attr.Flags = 0; attr.Data.Length = sizeof(attr_data); attr.Data.Value = attr_data;
    props[3].SchemaElementId = 103; props[3].Type = VaultElementType_Attribute; props[3].Data.Attribute = &attr;

    memset(&psid, 0, sizeof(psid));
    psid.SchemaElementId = 5; psid.Type = VaultElementType_Sid; psid.Data.Sid = sid_bytes;

    memset(&item, 0, sizeof(item));
    item.SchemaId = SCHEMA_WIN_PW;
    item.pResourceElement = &res;
    item.pIdentityElement = &ident;
    item.pAuthenticatorElement = &auth;
    item.pPackageSid = &psid;
    item.dwPropertiesCount = 4;
    item.pPropertyElements = props;

    /* Windows Vault rejects PackageSid != NULL */
    ok(VaultAddItem(hwin, &item, NULL, NULL, 0) == ERROR_INVALID_PARAMETER, "win vault PackageSid should fail\n");

    item.pPackageSid = NULL;
    ok(VaultAddItem(hwin, &item, NULL, NULL, 0) == ERROR_SUCCESS, "win vault Add failed\n");

    got = NULL;
    ok(VaultGetItem(hwin, &SCHEMA_WIN_PW, &res, &ident, NULL, NULL, 0, &got) == ERROR_SUCCESS, "win vault Get failed\n");
    if (got)
    {
        ok(got->pAuthenticatorElement && got->pAuthenticatorElement->Data.ByteArray.Length == sizeof(pw_bytes) &&
           !memcmp(got->pAuthenticatorElement->Data.ByteArray.Value, pw_bytes, sizeof(pw_bytes)),
           "win vault auth mismatch\n");
        ok(got->dwPropertiesCount == 4 && got->pPropertyElements[0].Data.UnsignedInt == 2, "win vault props\n");
        VaultFree(got);
    }

    ok(VaultRemoveItem(hwin, &SCHEMA_WIN_PW, &res, &ident, NULL, 0) == ERROR_SUCCESS, "win vault Remove failed\n");
    VaultCloseVault(&hwin);
}

/* VC-17: VaultFree(NULL) + cross-process persistence */
static void run_child_persist_check(void)
{
    HVAULT hweb = NULL;
    PVAULT_ITEM_TYPE schema = NULL;
    PVAULT_ITEM_W got = NULL;
    VAULT_ITEM_ELEMENT res = make_str_elem(1, (WCHAR *)L"https://persist.example/");
    VAULT_ITEM_ELEMENT ident = make_str_elem(2, (WCHAR *)L"PersistUser");

    ok(VaultOpenVault(&GUID_WEB_VAULT, 0, &hweb) == ERROR_SUCCESS, "child open web\n");
    ok(VaultGetItemType(hweb, &SCHEMA_PERSIST, 0, &schema) == ERROR_SUCCESS, "child get persisted schema\n");
    if (schema)
    {
        ok(!wcscmp(schema->FriendlyName, L"Persisted Schema"), "child schema name\n");
        VaultFree(schema);
    }

    ok(VaultGetItem(hweb, &SCHEMA_PERSIST, &res, &ident, NULL, NULL, 0, &got) == ERROR_SUCCESS,
       "child get persisted item\n");
    if (got)
    {
        ok(got->pAuthenticatorElement && !wcscmp(got->pAuthenticatorElement->Data.String, L"PersistSecret!"),
           "child persisted secret mismatch\n");
        VaultFree(got);
    }
    VaultCloseVault(&hweb);
}

static void test_persistence_and_free(const char *argv0)
{
    HVAULT hweb = NULL;
    VAULT_ITEM_ELEMENT_SCHEMA res_s = { 1, VaultElementType_String, 0, 0 };
    VAULT_ITEM_ELEMENT_SCHEMA id_s  = { 2, VaultElementType_String, 0, 0 };
    VAULT_ITEM_ELEMENT_SCHEMA au_s  = { 3, VaultElementType_String, 0, 0 };
    VAULT_ITEM_TYPE sc;
    VAULT_ITEM_W item;
    VAULT_ITEM_ELEMENT res = make_str_elem(1, (WCHAR *)L"https://persist.example/");
    VAULT_ITEM_ELEMENT ident = make_str_elem(2, (WCHAR *)L"PersistUser");
    VAULT_ITEM_ELEMENT auth = make_str_elem(3, (WCHAR *)L"PersistSecret!");
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    char cmdline[1024];
    DWORD exit_code = 1;
    BOOL ret;

    /* Safe NULL free */
    VaultFree(NULL);

    ok(VaultOpenVault(&GUID_WEB_VAULT, 0, &hweb) == ERROR_SUCCESS, "open web\n");
    VaultRemoveItem(hweb, &SCHEMA_PERSIST, &res, &ident, NULL, 0);
    VaultDeleteItemType(hweb, &SCHEMA_PERSIST, 0);

    memset(&sc, 0, sizeof(sc));
    sc.SchemaId = SCHEMA_PERSIST;
    sc.FriendlyName = (PWSTR)L"Persisted Schema";
    sc.Resource = &res_s;
    sc.Identity = &id_s;
    sc.Authenticator = &au_s;
    ok(VaultCreateItemType(hweb, sc, 0) == ERROR_SUCCESS, "create persist schema\n");

    memset(&item, 0, sizeof(item));
    item.SchemaId = SCHEMA_PERSIST;
    item.pResourceElement = &res;
    item.pIdentityElement = &ident;
    item.pAuthenticatorElement = &auth;
    ok(VaultAddItem(hweb, &item, NULL, NULL, 0) == ERROR_SUCCESS, "add persist item\n");
    VaultCloseVault(&hweb);

    /* Spawn child process to verify cross-process persistence */
    sprintf(cmdline, "\"%s\" vaultcli child", argv0);
    ret = CreateProcessA(NULL, cmdline, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    ok(ret, "CreateProcessA failed: %lu\n", GetLastError());
    if (ret)
    {
        ok(WaitForSingleObject(pi.hProcess, 30000) == WAIT_OBJECT_0, "child timed out\n");
        ok(GetExitCodeProcess(pi.hProcess, &exit_code) && exit_code == 0, "child exit %lu\n", exit_code);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }

    /* Reopen and clean up */
    ok(VaultOpenVault(&GUID_WEB_VAULT, 0, &hweb) == ERROR_SUCCESS, "reopen web\n");
    ok(VaultRemoveItem(hweb, &SCHEMA_PERSIST, &res, &ident, NULL, 0) == ERROR_SUCCESS, "cleanup persist item\n");
    ok(VaultDeleteItemType(hweb, &SCHEMA_PERSIST, 0) == ERROR_SUCCESS, "cleanup persist schema\n");
    VaultCloseVault(&hweb);
}

/* VC-18: COM / WinRT entry points */
static void test_com_winrt(void)
{
    typedef HRESULT (WINAPI *fn_can_unload)(void);
    typedef HRESULT (WINAPI *fn_get_class_obj)(REFCLSID, REFIID, LPVOID *);
    typedef HRESULT (WINAPI *fn_get_act_factory)(HSTRING, IActivationFactory **);
    HMODULE hvault = LoadLibraryA("vaultcli.dll");
    fn_can_unload p_can_unload;
    fn_get_class_obj p_get_class_obj;
    fn_get_act_factory p_get_act_factory;
    void *obj = (void *)0xdeadbeef;
    IActivationFactory *factory = (IActivationFactory *)0xdeadbeef;
    HSTRING hstr = NULL;
    GUID dummy = { 1, 2, 3, { 4, 5, 6, 7, 8, 9, 10, 11 } };

    ok(hvault != NULL, "LoadLibrary failed\n");
    if (!hvault) return;

    p_can_unload = (fn_can_unload)GetProcAddress(hvault, "DllCanUnloadNow");
    p_get_class_obj = (fn_get_class_obj)GetProcAddress(hvault, "DllGetClassObject");
    p_get_act_factory = (fn_get_act_factory)GetProcAddress(hvault, "DllGetActivationFactory");

    ok(p_can_unload() == S_OK, "DllCanUnloadNow != S_OK\n");

    ok(p_get_class_obj(&dummy, &IID_IUnknown, NULL) == E_INVALIDARG, "GetClassObject NULL ppv\n");
    ok(p_get_class_obj(&dummy, &IID_IUnknown, &obj) == CLASS_E_CLASSNOTAVAILABLE && obj == NULL,
       "GetClassObject unknown CLSID\n");

    ok(p_get_act_factory(NULL, NULL) == E_INVALIDARG, "GetActivationFactory NULL factory\n");
    ok(p_get_act_factory(NULL, &factory) == E_INVALIDARG && factory == NULL,
       "GetActivationFactory empty HSTRING\n");

    ok(SUCCEEDED(WindowsCreateString(L"NonExistent.Class", 17, &hstr)), "WindowsCreateString failed\n");
    factory = (IActivationFactory *)0xdeadbeef;
    ok(p_get_act_factory(hstr, &factory) == CLASS_E_CLASSNOTAVAILABLE && factory == NULL,
       "GetActivationFactory unknown class\n");
    WindowsDeleteString(hstr);

    /* Test WebAccountProvider and WebAccount activation factories */
    {
        IWebAccountProviderFactory *prov_factory = NULL;
        IWebAccountProvider *provider = NULL;
        IWebAccountProvider2 *provider2 = NULL;
        IWebAccountProvider3 *provider3 = NULL;
        IWebAccountProvider4 *provider4 = NULL;
        IWebAccountFactory *acct_factory = NULL;
        IWebAccount *account = NULL;
        IWebAccount2 *account2 = NULL;
        IMapView_HSTRING_HSTRING *props = NULL;
        IAsyncAction *signout_op = NULL;
        HSTRING hid = NULL, hdisp = NULL, huser = NULL, hout = NULL;
        WebAccountState state = WebAccountState_None;
        boolean is_sys = TRUE;
        UINT32 prop_size = 99;
        HRESULT hr;

        ok(SUCCEEDED(WindowsCreateString(L"Windows.Security.Credentials.WebAccountProvider", 47, &hstr)),
           "WindowsCreateString WebAccountProvider\n");
        factory = NULL;
        hr = p_get_act_factory(hstr, &factory);
        WindowsDeleteString(hstr);
        ok(hr == S_OK && factory != NULL, "GetActivationFactory WebAccountProvider got %#lx\n", hr);
        if (SUCCEEDED(hr) && factory)
        {
            hr = IActivationFactory_QueryInterface(factory, &IID_IWebAccountProviderFactory, (void **)&prov_factory);
            ok(hr == S_OK && prov_factory != NULL, "QI IWebAccountProviderFactory got %#lx\n", hr);
            IActivationFactory_Release(factory);
        }

        if (prov_factory)
        {
            WindowsCreateString(L"https://login.microsoft.com", 27, &hid);
            WindowsCreateString(L"Microsoft account", 17, &hdisp);
            hr = IWebAccountProviderFactory_CreateWebAccountProvider(prov_factory, hid, hdisp, NULL, &provider);
            ok(hr == S_OK && provider != NULL, "CreateWebAccountProvider got %#lx\n", hr);
            WindowsDeleteString(hid);
            WindowsDeleteString(hdisp);
            IWebAccountProviderFactory_Release(prov_factory);
        }

        if (provider)
        {
            hr = IWebAccountProvider_get_Id(provider, &hout);
            ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hout, NULL), L"https://login.microsoft.com"),
               "provider get_Id got %#lx\n", hr);
            WindowsDeleteString(hout);

            hr = IWebAccountProvider_QueryInterface(provider, &IID_IWebAccountProvider2, (void **)&provider2);
            ok(hr == S_OK && provider2 != NULL, "QI IWebAccountProvider2 got %#lx\n", hr);
            if (provider2)
            {
                hr = IWebAccountProvider2_get_Authority(provider2, &hout);
                ok(hr == S_OK, "get_Authority got %#lx\n", hr);
                WindowsDeleteString(hout);
                IWebAccountProvider2_Release(provider2);
            }

            hr = IWebAccountProvider_QueryInterface(provider, &IID_IWebAccountProvider3, (void **)&provider3);
            ok(hr == S_OK && provider3 != NULL, "QI IWebAccountProvider3 got %#lx\n", hr);
            if (provider3) IWebAccountProvider3_Release(provider3);

            hr = IWebAccountProvider_QueryInterface(provider, &IID_IWebAccountProvider4, (void **)&provider4);
            ok(hr == S_OK && provider4 != NULL, "QI IWebAccountProvider4 got %#lx\n", hr);
            if (provider4)
            {
                hr = IWebAccountProvider4_get_IsSystemProvider(provider4, &is_sys);
                ok(hr == S_OK && !is_sys, "get_IsSystemProvider got %#lx %d\n", hr, is_sys);
                IWebAccountProvider4_Release(provider4);
            }
        }

        ok(SUCCEEDED(WindowsCreateString(L"Windows.Security.Credentials.WebAccount", 39, &hstr)),
           "WindowsCreateString WebAccount\n");
        factory = NULL;
        hr = p_get_act_factory(hstr, &factory);
        WindowsDeleteString(hstr);
        ok(hr == S_OK && factory != NULL, "GetActivationFactory WebAccount got %#lx\n", hr);
        if (SUCCEEDED(hr) && factory)
        {
            hr = IActivationFactory_QueryInterface(factory, &IID_IWebAccountFactory, (void **)&acct_factory);
            ok(hr == S_OK && acct_factory != NULL, "QI IWebAccountFactory got %#lx\n", hr);
            IActivationFactory_Release(factory);
        }

        if (acct_factory && provider)
        {
            WindowsCreateString(L"user@example.com", 16, &huser);
            hr = IWebAccountFactory_CreateWebAccount(acct_factory, provider, huser, WebAccountState_Connected, &account);
            ok(hr == S_OK && account != NULL, "CreateWebAccount got %#lx\n", hr);
            WindowsDeleteString(huser);
        }
        if (acct_factory) IWebAccountFactory_Release(acct_factory);

        if (account)
        {
            hr = IWebAccount_get_State(account, &state);
            ok(hr == S_OK && state == WebAccountState_Connected, "get_State got %#lx %d\n", hr, state);
            hr = IWebAccount_get_UserName(account, &hout);
            ok(hr == S_OK && !wcscmp(WindowsGetStringRawBuffer(hout, NULL), L"user@example.com"),
               "get_UserName got %#lx\n", hr);
            WindowsDeleteString(hout);

            hr = IWebAccount_QueryInterface(account, &IID_IWebAccount2, (void **)&account2);
            ok(hr == S_OK && account2 != NULL, "QI IWebAccount2 got %#lx\n", hr);
            if (account2)
            {
                hr = IWebAccount2_get_Properties(account2, &props);
                ok(hr == S_OK && props != NULL, "get_Properties got %#lx\n", hr);
                if (props)
                {
                    hr = IMapView_HSTRING_HSTRING_get_Size(props, &prop_size);
                    ok(hr == S_OK && prop_size == 0, "props get_Size got %#lx %u\n", hr, prop_size);
                    IMapView_HSTRING_HSTRING_Release(props);
                }

                {
                    IAsyncOperation_IRandomAccessStream *pic_op = NULL;
                    IRandomAccessStream *pic_stream = (void *)0xdeadbeef;
                    hr = IWebAccount2_GetPictureAsync(account2, WebAccountPictureSize_Size64x64, &pic_op);
                    ok(hr == S_OK && pic_op != NULL, "GetPictureAsync got %#lx\n", hr);
                    if (pic_op)
                    {
                        hr = IAsyncOperation_IRandomAccessStream_GetResults(pic_op, &pic_stream);
                        ok(FAILED(hr) && pic_stream == NULL,
                           "GetPictureAsync GetResults should fail when no picture exists, got hr=%#lx stream=%p\n",
                           hr, pic_stream);
                        IAsyncOperation_IRandomAccessStream_Release(pic_op);
                    }
                }

                hr = IWebAccount2_SignOutAsync(account2, &signout_op);
                ok(hr == S_OK && signout_op != NULL, "SignOutAsync got %#lx\n", hr);
                if (signout_op)
                {
                    hr = IAsyncAction_GetResults(signout_op);
                    ok(hr == S_OK, "SignOutAsync GetResults got %#lx\n", hr);
                    IAsyncAction_Release(signout_op);
                }
                IWebAccount2_Release(account2);
            }
            IWebAccount_Release(account);
        }
        if (provider) IWebAccountProvider_Release(provider);
    }

    FreeLibrary(hvault);
}

static void run_wow64_vault_write(void)
{
    HVAULT hweb = NULL;
    VAULT_ITEM_ELEMENT_SCHEMA res_s = { 1, VaultElementType_String, 0, 0 };
    VAULT_ITEM_ELEMENT_SCHEMA id_s  = { 2, VaultElementType_String, 0, 0 };
    VAULT_ITEM_ELEMENT_SCHEMA au_s  = { 3, VaultElementType_String, 0, 0 };
    VAULT_ITEM_TYPE sc;
    VAULT_ITEM_W item;
    VAULT_ITEM_ELEMENT res = make_str_elem(1, (WCHAR *)L"https://wow64.example/");
    VAULT_ITEM_ELEMENT ident = make_str_elem(2, (WCHAR *)L"WoW64User");
    VAULT_ITEM_ELEMENT auth = make_str_elem(3, (WCHAR *)L"WoW64Secret!");

    ok(VaultOpenVault(&GUID_WEB_VAULT, 0, &hweb) == ERROR_SUCCESS, "wow64 write open\n");
    VaultRemoveItem(hweb, &SCHEMA_PERSIST, &res, &ident, NULL, 0);
    VaultDeleteItemType(hweb, &SCHEMA_PERSIST, 0);

    memset(&sc, 0, sizeof(sc));
    sc.SchemaId = SCHEMA_PERSIST;
    sc.FriendlyName = (PWSTR)L"WoW64 Schema";
    sc.Resource = &res_s;
    sc.Identity = &id_s;
    sc.Authenticator = &au_s;
    ok(VaultCreateItemType(hweb, sc, 0) == ERROR_SUCCESS, "wow64 create schema\n");

    memset(&item, 0, sizeof(item));
    item.SchemaId = SCHEMA_PERSIST;
    item.pszCredentialFriendlyName = (PWSTR)L"WoW64 Item";
    item.pResourceElement = &res;
    item.pIdentityElement = &ident;
    item.pAuthenticatorElement = &auth;
    ok(VaultAddItem(hweb, &item, NULL, NULL, 0) == ERROR_SUCCESS, "wow64 add item\n");
    VaultCloseVault(&hweb);
}

static void run_wow64_vault_read_cleanup(void)
{
    HVAULT hweb = NULL;
    PVAULT_ITEM_TYPE schema = NULL;
    PVAULT_ITEM_W got = NULL;
    VAULT_ITEM_ELEMENT res = make_str_elem(1, (WCHAR *)L"HTTPS://WOW64.EXAMPLE/");
    VAULT_ITEM_ELEMENT ident = make_str_elem(2, (WCHAR *)L"wow64user");

    ok(VaultOpenVault(&GUID_WEB_VAULT, 0, &hweb) == ERROR_SUCCESS, "wow64 read open\n");
    ok(VaultGetItemType(hweb, &SCHEMA_PERSIST, 0, &schema) == ERROR_SUCCESS && schema != NULL,
       "wow64 read schema\n");
    if (schema)
    {
        ok(!wcscmp(schema->FriendlyName, L"WoW64 Schema"), "wow64 schema name\n");
        VaultFree(schema);
    }

    ok(VaultGetItem(hweb, &SCHEMA_PERSIST, &res, &ident, NULL, NULL, 0, &got) == ERROR_SUCCESS && got != NULL,
       "wow64 read item\n");
    if (got)
    {
        ok(got->pszCredentialFriendlyName && !wcscmp(got->pszCredentialFriendlyName, L"WoW64 Item"),
           "wow64 item friendly name\n");
        ok(got->pAuthenticatorElement && !wcscmp(got->pAuthenticatorElement->Data.String, L"WoW64Secret!"),
           "wow64 item secret mismatch\n");
        VaultFree(got);
    }

    ok(VaultRemoveItem(hweb, &SCHEMA_PERSIST, &res, &ident, NULL, 0) == ERROR_SUCCESS, "wow64 remove item\n");
    ok(VaultDeleteItemType(hweb, &SCHEMA_PERSIST, 0) == ERROR_SUCCESS, "wow64 delete schema\n");
    VaultCloseVault(&hweb);
}

START_TEST(vaultcli)
{
    char **argv;
    int argc = winetest_get_mainargs(&argv);

    if (argc >= 3 && !strcmp(argv[2], "child"))
    {
        run_child_persist_check();
        return;
    }
    if (argc >= 3 && !strcmp(argv[2], "wow64_write"))
    {
        run_wow64_vault_write();
        return;
    }
    if (argc >= 3 && !strcmp(argv[2], "wow64_read"))
    {
        run_wow64_vault_read_cleanup();
        return;
    }

    test_abi_layouts();
    test_exports_and_apiset();
    test_vault_lifecycle_and_info();
    test_schemas();
    test_items_crud_and_query();
    test_all_element_types();
    test_windows_vault();
    test_persistence_and_free(argv[0]);
    test_com_winrt();
}
