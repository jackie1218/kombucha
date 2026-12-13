/*
 * Application Compatibility (apphelp.dll) internal definitions
 *
 * Copyright 2026 Wine contributors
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

#ifndef __APPHELP_PRIVATE_H
#define __APPHELP_PRIVATE_H

#include <stdarg.h>
#include <stddef.h>
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winternl.h"
#include "appcompatapi.h"

typedef enum _PATH_TYPE {
    DOS_PATH = 0,
    NT_PATH  = 1
} PATH_TYPE;

typedef WORD  TAG;
typedef DWORD TAGID;
typedef DWORD TAGREF;
typedef DWORD INDEXID;
typedef HANDLE PDB;
typedef HANDLE HSDB;
typedef HANDLE HAPPHELPINFOCONTEXT;

#define TAG_NULL        ((TAG)0x0000)
#define TAGID_NULL      ((TAGID)0x00000000)
#define TAGID_ROOT      ((TAGID)0x00000000)
#define TAGREF_NULL     ((TAGREF)0x00000000)
#define TAGREF_ROOT     ((TAGREF)0x00000000)

/* Tag type masks */
#define TAG_TYPE_MASK       0xF000
#define TAG_TYPE_NULL       0x1000
#define TAG_TYPE_BYTE       0x2000
#define TAG_TYPE_WORD       0x3000
#define TAG_TYPE_DWORD      0x4000
#define TAG_TYPE_QWORD      0x5000
#define TAG_TYPE_STRINGREF  0x6000
#define TAG_TYPE_LIST       0x7000
#define TAG_TYPE_STRING     0x8000
#define TAG_TYPE_BINARY     0x9000

#define GETTAGTYPE(t)       ((t) & TAG_TYPE_MASK)

/* Standard SDB tags */
#define TAG_INCLUDE                     (0x0001 | TAG_TYPE_NULL)
#define TAG_GENERAL                     (0x0002 | TAG_TYPE_NULL)
#define TAG_MATCH_LOGIC_NOT             (0x0003 | TAG_TYPE_NULL)
#define TAG_APPLY_ALL_SHIMS             (0x0004 | TAG_TYPE_NULL)
#define TAG_USE_SERVICE_PACK_FILES      (0x0005 | TAG_TYPE_NULL)
#define TAG_MITIGATION_OS               (0x0006 | TAG_TYPE_NULL)
#define TAG_BLOCK_UPGRADE               (0x0007 | TAG_TYPE_NULL)
#define TAG_INCLUDEEXE                  (0x0008 | TAG_TYPE_NULL)
#define TAG_RAC_EVENT_OFF               (0x0009 | TAG_TYPE_NULL)
#define TAG_TELEMETRY_OFF               (0x000A | TAG_TYPE_NULL)
#define TAG_SHIM_ENGINE_OFF             (0x000B | TAG_TYPE_NULL)
#define TAG_LAYER_PROPAGATION_OFF       (0x000C | TAG_TYPE_NULL)
#define TAG_REINSTALL_UPGRADE           (0x000D | TAG_TYPE_NULL)

#define TAG_MATCH_MODE                  (0x0001 | TAG_TYPE_WORD)
#define TAG_TAG                         (0x0008 | TAG_TYPE_WORD)
#define TAG_INDEX_TAG                   (0x0801 | TAG_TYPE_WORD)
#define TAG_INDEX_KEY                   (0x0802 | TAG_TYPE_WORD)

#define TAG_SIZE                        (0x0001 | TAG_TYPE_DWORD)
#define TAG_OFFSET                      (0x0002 | TAG_TYPE_DWORD)
#define TAG_CHECKSUM                    (0x0003 | TAG_TYPE_DWORD)
#define TAG_SHIM_TAGID                  (0x0004 | TAG_TYPE_DWORD)
#define TAG_PATCH_TAGID                 (0x0005 | TAG_TYPE_DWORD)
#define TAG_MODULE_TYPE                 (0x0006 | TAG_TYPE_DWORD)
#define TAG_VERDATEHI                   (0x0007 | TAG_TYPE_DWORD)
#define TAG_VERDATELO                   (0x0008 | TAG_TYPE_DWORD)
#define TAG_VERFILEOS                   (0x0009 | TAG_TYPE_DWORD)
#define TAG_VERFILETYPE                 (0x000A | TAG_TYPE_DWORD)
#define TAG_PE_CHECKSUM                 (0x000B | TAG_TYPE_DWORD)
#define TAG_PREVOSMAJORVER              (0x000C | TAG_TYPE_DWORD)
#define TAG_PREVOSMINORVER              (0x000D | TAG_TYPE_DWORD)
#define TAG_PREVOSPLATFORMID            (0x000E | TAG_TYPE_DWORD)
#define TAG_PREVOSBUILDNO               (0x000F | TAG_TYPE_DWORD)
#define TAG_PROBLEMSEVERITY             (0x0010 | TAG_TYPE_DWORD)
#define TAG_LANGID                      (0x0011 | TAG_TYPE_DWORD)
#define TAG_VER_LANGUAGE                (0x0012 | TAG_TYPE_DWORD)
#define TAG_ENGINE                      (0x0014 | TAG_TYPE_DWORD)
#define TAG_HTMLHELPID                  (0x0015 | TAG_TYPE_DWORD)
#define TAG_INDEX_FLAGS                 (0x0016 | TAG_TYPE_DWORD)
#define TAG_FLAGS                       (0x0017 | TAG_TYPE_DWORD)
#define TAG_DATA_VALUETYPE              (0x0018 | TAG_TYPE_DWORD)
#define TAG_DATA_DWORD                  (0x0019 | TAG_TYPE_DWORD)
#define TAG_LAYER_TAGID                 (0x001A | TAG_TYPE_DWORD)
#define TAG_MSI_TRANSFORM_TAGID         (0x001B | TAG_TYPE_DWORD)
#define TAG_LINKER_VERSION              (0x001C | TAG_TYPE_DWORD)
#define TAG_LINK_DATE                   (0x001D | TAG_TYPE_DWORD)
#define TAG_UPTO_LINK_DATE              (0x001E | TAG_TYPE_DWORD)
#define TAG_OS_SERVICE_PACK             (0x001F | TAG_TYPE_DWORD)
#define TAG_FLAG_TAGID                  (0x0020 | TAG_TYPE_DWORD)
#define TAG_RUNTIME_PLATFORM            (0x0021 | TAG_TYPE_DWORD)
#define TAG_OS_SKU                      (0x0022 | TAG_TYPE_DWORD)
#define TAG_OS_PLATFORM                 (0x0023 | TAG_TYPE_DWORD)
#define TAG_APP_NAME_RC_ID              (0x0024 | TAG_TYPE_DWORD)
#define TAG_VENDOR_NAME_RC_ID           (0x0025 | TAG_TYPE_DWORD)
#define TAG_SUMMARY_MSG_RC_ID           (0x0026 | TAG_TYPE_DWORD)
#define TAG_VISTA_SKU                   (0x0027 | TAG_TYPE_DWORD)
#define TAG_DESCRIPTION_RC_ID           (0x0028 | TAG_TYPE_DWORD)
#define TAG_PARAMETER1_RC_ID            (0x0029 | TAG_TYPE_DWORD)
#define TAG_TAGID                       (0x002A | TAG_TYPE_DWORD)

#define TAG_TIME                        (0x0001 | TAG_TYPE_QWORD)
#define TAG_BIN_FILE_VERSION            (0x0002 | TAG_TYPE_QWORD)
#define TAG_BIN_PRODUCT_VERSION         (0x0003 | TAG_TYPE_QWORD)
#define TAG_MODTIME                     (0x0004 | TAG_TYPE_QWORD)
#define TAG_FLAG_MASK_KERNEL            (0x0005 | TAG_TYPE_QWORD)
#define TAG_UPTO_BIN_PRODUCT_VERSION    (0x0006 | TAG_TYPE_QWORD)
#define TAG_DATA_QWORD                  (0x0007 | TAG_TYPE_QWORD)
#define TAG_FLAG_MASK_USER              (0x0008 | TAG_TYPE_QWORD)
#define TAG_FLAGS_NTVDM1                (0x0009 | TAG_TYPE_QWORD)
#define TAG_FLAGS_NTVDM2                (0x000A | TAG_TYPE_QWORD)
#define TAG_FLAGS_NTVDM3                (0x000B | TAG_TYPE_QWORD)
#define TAG_FLAG_MASK_SHELL             (0x000C | TAG_TYPE_QWORD)
#define TAG_UPTO_BIN_FILE_VERSION       (0x000D | TAG_TYPE_QWORD)
#define TAG_FLAG_MASK_FUSION            (0x000E | TAG_TYPE_QWORD)
#define TAG_FLAG_PROCESSPARAM           (0x000F | TAG_TYPE_QWORD)
#define TAG_FLAG_LUA                    (0x0010 | TAG_TYPE_QWORD)
#define TAG_FLAG_INSTALL                (0x0011 | TAG_TYPE_QWORD)

#define TAG_NAME                        (0x0001 | TAG_TYPE_STRINGREF)
#define TAG_DESCRIPTION                 (0x0002 | TAG_TYPE_STRINGREF)
#define TAG_MODULE                      (0x0003 | TAG_TYPE_STRINGREF)
#define TAG_API                         (0x0004 | TAG_TYPE_STRINGREF)
#define TAG_VENDOR                      (0x0005 | TAG_TYPE_STRINGREF)
#define TAG_APP_NAME                    (0x0006 | TAG_TYPE_STRINGREF)
#define TAG_COMMAND_LINE                (0x0008 | TAG_TYPE_STRINGREF)
#define TAG_COMPANY_NAME                (0x0009 | TAG_TYPE_STRINGREF)
#define TAG_DLLFILE                     (0x000A | TAG_TYPE_STRINGREF)
#define TAG_WILDCARD_NAME               (0x000B | TAG_TYPE_STRINGREF)
#define TAG_PRODUCT_NAME                (0x0010 | TAG_TYPE_STRINGREF)
#define TAG_PRODUCT_VERSION             (0x0011 | TAG_TYPE_STRINGREF)
#define TAG_FILE_DESCRIPTION            (0x0012 | TAG_TYPE_STRINGREF)
#define TAG_FILE_VERSION                (0x0013 | TAG_TYPE_STRINGREF)
#define TAG_ORIGINAL_FILENAME           (0x0014 | TAG_TYPE_STRINGREF)
#define TAG_INTERNAL_NAME               (0x0015 | TAG_TYPE_STRINGREF)
#define TAG_LEGAL_COPYRIGHT             (0x0016 | TAG_TYPE_STRINGREF)
#define TAG_16BIT_DESCRIPTION           (0x0017 | TAG_TYPE_STRINGREF)
#define TAG_APPHELP_TITLE               (0x0018 | TAG_TYPE_STRINGREF)
#define TAG_APPHELP_DETAILS             (0x0019 | TAG_TYPE_STRINGREF)
#define TAG_APPHELP_LINK                (0x001A | TAG_TYPE_STRINGREF)
#define TAG_APPHELP_CONTACT             (0x001B | TAG_TYPE_STRINGREF)
#define TAG_SXS_MANIFEST                (0x001C | TAG_TYPE_STRINGREF)
#define TAG_DATA_STRING                 (0x001D | TAG_TYPE_STRINGREF)
#define TAG_MSI_TRANSFORM_FILE          (0x001E | TAG_TYPE_STRINGREF)
#define TAG_16BIT_MODULE_NAME           (0x001F | TAG_TYPE_STRINGREF)
#define TAG_LAYER_DISPLAYNAME           (0x0020 | TAG_TYPE_STRINGREF)
#define TAG_COMPILER_VERSION            (0x0021 | TAG_TYPE_STRINGREF)
#define TAG_ACTION_TYPE                 (0x0022 | TAG_TYPE_STRINGREF)
#define TAG_EXPORT_NAME                 (0x0023 | TAG_TYPE_STRINGREF)
#define TAG_URL                         (0x0024 | TAG_TYPE_STRINGREF)

#define TAG_DATABASE                    (0x0001 | TAG_TYPE_LIST)
#define TAG_LIBRARY                     (0x0002 | TAG_TYPE_LIST)
#define TAG_INEXCLUDE                   (0x0003 | TAG_TYPE_LIST)
#define TAG_SHIM                        (0x0004 | TAG_TYPE_LIST)
#define TAG_PATCH                       (0x0005 | TAG_TYPE_LIST)
#define TAG_APP                         (0x0006 | TAG_TYPE_LIST)
#define TAG_EXE                         (0x0007 | TAG_TYPE_LIST)
#define TAG_MATCHING_FILE               (0x0008 | TAG_TYPE_LIST)
#define TAG_SHIM_REF                    (0x0009 | TAG_TYPE_LIST)
#define TAG_PATCH_REF                   (0x000A | TAG_TYPE_LIST)
#define TAG_LAYER                       (0x000B | TAG_TYPE_LIST)
#define TAG_FILE                        (0x000C | TAG_TYPE_LIST)
#define TAG_APPHELP                     (0x000D | TAG_TYPE_LIST)
#define TAG_LINK                        (0x000E | TAG_TYPE_LIST)
#define TAG_DATA                        (0x000F | TAG_TYPE_LIST)
#define TAG_MSI_TRANSFORM               (0x0010 | TAG_TYPE_LIST)
#define TAG_MSI_TRANSFORM_REF           (0x0011 | TAG_TYPE_LIST)
#define TAG_MSI_PACKAGE                 (0x0012 | TAG_TYPE_LIST)
#define TAG_FLAG                        (0x0013 | TAG_TYPE_LIST)
#define TAG_MSI_CUSTOM_ACTION           (0x0014 | TAG_TYPE_LIST)
#define TAG_FLAG_REF                    (0x0015 | TAG_TYPE_LIST)
#define TAG_ACTION                      (0x0016 | TAG_TYPE_LIST)
#define TAG_LOOKUP                      (0x0017 | TAG_TYPE_LIST)
#define TAG_STRINGTABLE                 (0x0801 | TAG_TYPE_LIST)
#define TAG_INDEXES                     (0x0802 | TAG_TYPE_LIST)
#define TAG_INDEX                       (0x0803 | TAG_TYPE_LIST)

#define TAG_STRINGTABLE_ITEM            (0x0801 | TAG_TYPE_STRING)

#define TAG_PATCH_BITS                  (0x0002 | TAG_TYPE_BINARY)
#define TAG_FILE_BITS                   (0x0003 | TAG_TYPE_BINARY)
#define TAG_EXE_ID                      (0x0004 | TAG_TYPE_BINARY)
#define TAG_DATA_BITS                   (0x0005 | TAG_TYPE_BINARY)
#define TAG_MSI_PACKAGE_ID              (0x0006 | TAG_TYPE_BINARY)
#define TAG_DATABASE_ID                 (0x0007 | TAG_TYPE_BINARY)
#define TAG_INDEX_BITS                  (0x0801 | TAG_TYPE_BINARY)

/* SDB header magic */
#define SDB_MAGIC                       0x66626473 /* 'sdbf' */
#define SDB_HEADER_SIZE                 12

/* Standard database types */
#define SDB_DATABASE_MAIN_SHIM          0x80030000
#define SDB_DATABASE_MAIN_MSI           0x80020000
#define SDB_DATABASE_MAIN_DRIVERS       0x80040000
#define SDB_DATABASE_MAIN_TEST          0x80010000
#define SDB_DATABASE_MAIN_MASK          0x000F0000
#define HID_DOS_PATHS                   0x00000001
#define HID_DATABASE_FULLPATH           0x00000002
#define HID_NO_DATABASE                 0x00000004
#define HID_DATABASE_TYPE_MASK          0xF00F0000

/* PDB selector bits in TAGREF */
#define PDB_MAIN                        0x00000000
#define PDB_LOCAL                       0x80000000
#define PDB_CUSTOM_MASK                 0xF0000000
#define PDB_TAGID_MASK                  0x0FFFFFFF

/* Max query result slots */
#define SDB_MAX_EXES                    16
#define SDB_MAX_LAYERS                  8
#define SDB_MAX_SDBS                    16

/* File image types */
#define IMAGE_TYPE_NONE                 0
#define IMAGE_TYPE_WIN32                1
#define IMAGE_TYPE_WIN64                2
#define IMAGE_TYPE_WIN16                3
#define IMAGE_TYPE_DOS                  4
#define IMAGE_TYPE_OS2                  5

/* Attribute flags */
#define ATTRIBUTE_AVAILABLE             0x00000001
#define ATTRIBUTE_FAILED                0x00000002

typedef struct _SDB_HEADER {
    DWORD major;
    DWORD minor;
    DWORD magic;
} SDB_HEADER;

typedef struct _ATTRINFO {
    TAG   type;
    DWORD flags;
    union {
        ULONGLONG qw_val;
        DWORD     dw_val;
        LPWSTR    str_val;
    } u;
} ATTRINFO, *PATTRINFO;

typedef struct _DB_INFORMATION {
    DWORD  flags;
    DWORD  major;
    DWORD  minor;
    LPWSTR description;
    GUID   id;
    DWORD  runtime_platform;
} DB_INFORMATION, *PDB_INFORMATION;

typedef struct _FIND_INFO {
    TAGID   ti_index;
    TAGID   ti_current;
    TAGID   ti_end;
    TAG     tag_list;
    TAG     tag_key;
    DWORD   flags;
    ULONGLONG key;
    GUID    guid_key;
} FIND_INFO, *PFIND_INFO;

typedef struct _SDBQUERYRESULT {
    TAGREF tr_exes[SDB_MAX_EXES];
    DWORD  exe_flags[SDB_MAX_EXES];
    TAGREF tr_layers[SDB_MAX_LAYERS];
    DWORD  layer_flags;
    DWORD  exe_count;
    DWORD  layer_count;
    GUID   id;
    DWORD  custom_sdb_map;
    GUID   custom_sdb_guids[SDB_MAX_SDBS];
} SDBQUERYRESULT, *PSDBQUERYRESULT;

typedef struct _APPHELP_DATA {
    DWORD  size;
    DWORD  severity;
    DWORD  htmlhelp_id;
    DWORD  flags;
    LPCWSTR app_name;
    LPCWSTR vendor_name;
    LPCWSTR summary;
    LPCWSTR link_url;
    LPCWSTR link_text;
    LPCWSTR details_db_path;
    GUID   db_guid;
    GUID   exe_id;
} APPHELP_DATA, *PAPPHELP_DATA;

typedef struct _SDB_STRINGTABLE_ENTRY {
    WCHAR *str;
    TAGID  offset;
} SDB_STRINGTABLE_ENTRY;

typedef struct _SDB_INDEX_DECL {
    TAG   which;
    TAG   key;
    DWORD entries;
    BOOL  unique;
    BOOL  active;
    TAGID ti_index;
} SDB_INDEX_DECL;

struct sdb_db {
    DWORD  magic;
    BOOL   write_mode;
    BYTE  *data;
    DWORD  size;
    DWORD  capacity;
    DWORD  major;
    DWORD  minor;
    TAGID  ti_stringtable;
    HANDLE file_handle;
    WCHAR  path[MAX_PATH];
    /* String table builder for write mode */
    SDB_STRINGTABLE_ENTRY *strings;
    DWORD  string_count;
    DWORD  string_cap;
    /* Declared indexes */
    SDB_INDEX_DECL *indexes;
    DWORD  index_count;
    DWORD  index_cap;
};

#define SDB_DB_MAGIC    0x53444244 /* 'SDBD' */
#define SDB_CTX_MAGIC   0x53444243 /* 'SDBC' */

struct sdb_ctx {
    DWORD          magic;
    DWORD          flags;
    struct sdb_db *main_db;
    struct sdb_db *local_db;
    struct sdb_db *custom_dbs[SDB_MAX_SDBS];
    GUID           custom_guids[SDB_MAX_SDBS];
    DWORD          custom_count;
};

/* Internal helpers shared across apphelp C files */
struct sdb_db *sdb_validate_pdb(PDB pdb);
struct sdb_ctx *sdb_validate_hsdb(HSDB hsdb);
BOOL sdb_ensure_capacity(struct sdb_db *db, DWORD extra);
DWORD sdb_get_tag_total_size(struct sdb_db *db, TAGID ti);
DWORD sdb_get_tag_header_size(TAG tag);

/* Core SDB APIs exported from sdbapi.c and called internally */
PDB WINAPI SdbOpenDatabase(LPCWSTR path, PATH_TYPE type);
PDB WINAPI SdbCreateDatabase(LPCWSTR path, PATH_TYPE type);
void WINAPI SdbCloseDatabase(PDB pdb);
void WINAPI SdbCloseDatabaseWrite(PDB pdb);
HSDB WINAPI SdbInitDatabase(DWORD flags, LPCWSTR path);
HSDB WINAPI SdbInitDatabaseEx(DWORD flags, LPCWSTR path, WORD image_type);
void WINAPI SdbReleaseDatabase(HSDB hsdb);
TAG WINAPI SdbGetTagFromTagID(PDB pdb, TAGID ti);
DWORD WINAPI SdbGetTagDataSize(PDB pdb, TAGID ti);
TAGID WINAPI SdbGetFirstChild(PDB pdb, TAGID parent);
TAGID WINAPI SdbGetNextChild(PDB pdb, TAGID parent, TAGID prev);
TAGID WINAPI SdbFindFirstTag(PDB pdb, TAGID parent, TAG tag);
TAGID WINAPI SdbFindNextTag(PDB pdb, TAGID parent, TAGID prev);
TAGID WINAPI SdbFindFirstNamedTag(PDB pdb, TAGID parent, TAG list_tag, TAG name_tag, LPCWSTR name);
LPWSTR WINAPI SdbGetStringTagPtr(PDB pdb, TAGID ti);
PVOID WINAPI SdbGetBinaryTagData(PDB pdb, TAGID ti);
BYTE WINAPI SdbReadBYTETag(PDB pdb, TAGID ti, BYTE def);
WORD WINAPI SdbReadWORDTag(PDB pdb, TAGID ti, WORD def);
DWORD WINAPI SdbReadDWORDTag(PDB pdb, TAGID ti, DWORD def);
ULONGLONG WINAPI SdbReadQWORDTag(PDB pdb, TAGID ti, ULONGLONG def);
BOOL WINAPI SdbReadStringTag(PDB pdb, TAGID ti, LPWSTR buf, DWORD len);
BOOL WINAPI SdbReadBinaryTag(PDB pdb, TAGID ti, PBYTE buf, DWORD len);
BOOL WINAPI SdbTagRefToTagID(HSDB hsdb, TAGREF tr, PDB *pdb, TAGID *ti);
BOOL WINAPI SdbTagIDToTagRef(HSDB hsdb, PDB pdb, TAGID ti, TAGREF *tr);
BOOL WINAPI SdbGUIDToString(const GUID *guid, LPWSTR buf, DWORD len);
BOOL WINAPI SdbGUIDFromString(LPCWSTR str, GUID *guid);
BOOL WINAPI SdbIsNullGUID(const GUID *guid);
BOOL WINAPI SdbGetDatabaseID(PDB pdb, GUID *guid);
BOOL WINAPI SdbGetStandardDatabaseGUID(DWORD db_type, GUID *guid);
BOOL WINAPI SdbGetPathSystemSdb(LPWSTR path, DWORD size, LPCWSTR name, HSDB hsdb);
TAGID WINAPI SdbFindFirstDWORDIndexedTag(PDB pdb, TAG which, TAG key, DWORD find_key, PFIND_INFO info);
TAGID WINAPI SdbFindFirstGUIDIndexedTag(PDB pdb, TAG which, TAG key, const GUID *find_key, PFIND_INFO info);
TAGID WINAPI SdbFindNextGUIDIndexedTag(PDB pdb, PFIND_INFO info);
BOOL WINAPI SdbGetDatabaseVersion(LPCWSTR path, LPDWORD major, LPDWORD minor);
BOOL WINAPI SdbGetFileAttributes(LPCWSTR path, PATTRINFO *attr_info, LPDWORD attr_count);
BOOL WINAPI SdbFreeFileAttributes(PATTRINFO attr_info);
void WINAPI SdbGetAppPatchDir(HSDB hsdb, LPWSTR path, DWORD size);
BOOL WINAPI SdbGetPermLayerKeys(LPCWSTR path, LPWSTR layers, LPDWORD size, DWORD flags);
BOOL WINAPI SdbSetPermLayerKeys(LPCWSTR path, LPCWSTR layers, BOOL machine);
BOOL WINAPI SdbDeletePermLayerKeys(LPCWSTR path, BOOL machine);
ULONGLONG WINAPI SdbMakeIndexKeyFromString(LPCWSTR str);
INDEXID WINAPI SdbGetIndex(PDB pdb, TAG which, TAG key, LPDWORD flags);
BOOL WINAPI SdbOpenLocalDatabase(HSDB hsdb, LPCWSTR path);
void WINAPI SdbCloseLocalDatabase(HSDB hsdb);
PDB WINAPI SdbGetLocalPDB(HSDB hsdb);
PDB WINAPI SdbGetPDBFromGUID(HSDB hsdb, const GUID *guid);
BOOL WINAPI SdbPackAppCompatData(HSDB hsdb, PSDBQUERYRESULT query, PVOID *data, DWORD *size);
BOOL WINAPI SdbUnpackAppCompatData(HSDB hsdb, LPCWSTR exe_path, PVOID data, PSDBQUERYRESULT query);
DWORD WINAPI SdbGetAppCompatDataSize(PVOID data);
BOOL WINAPI SdbGetMatchingExe(HSDB hsdb, LPCWSTR path, LPCWSTR module_name, LPCWSTR env, DWORD flags, PSDBQUERYRESULT result);
void WINAPI SdbReleaseMatchingExe(HSDB hsdb, TAGREF tr);

#endif /* __APPHELP_PRIVATE_H */
