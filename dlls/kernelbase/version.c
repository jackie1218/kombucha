/*
 * Implementation of VERSION.DLL
 *
 * Copyright 1996,1997 Marcus Meissner
 * Copyright 1997 David Cuthbert
 * Copyright 1999 Ulrich Weigand
 * Copyright 2005 Paul Vriens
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
 *
 */

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/types.h>

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winver.h"
#include "winuser.h"
#include "winnls.h"
#include "winternl.h"
#include "winerror.h"
#include "appmodel.h"

#include "kernelbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ver);

typedef struct
{
    WORD offset;
    WORD length;
    WORD flags;
    WORD id;
    WORD handle;
    WORD usage;
} NE_NAMEINFO;

typedef struct
{
    WORD  type_id;
    WORD  count;
    DWORD resloader;
} NE_TYPEINFO;

struct version_info
{
    DWORD major;
    DWORD minor;
    DWORD build;
};

/***********************************************************************
 * Version Info Structure
 */

typedef struct
{
    WORD  wLength;
    WORD  wValueLength;
    CHAR  szKey[1];
#if 0   /* variable length structure */
    /* DWORD aligned */
    BYTE  Value[];
    /* DWORD aligned */
    VS_VERSION_INFO_STRUCT16 Children[];
#endif
} VS_VERSION_INFO_STRUCT16;

typedef struct
{
    WORD  wLength;
    WORD  wValueLength;
    WORD  wType; /* 1:Text, 0:Binary */
    WCHAR szKey[1];
#if 0   /* variable length structure */
    /* DWORD aligned */
    BYTE  Value[];
    /* DWORD aligned */
    VS_VERSION_INFO_STRUCT32 Children[];
#endif
} VS_VERSION_INFO_STRUCT32;

#define VersionInfoIs16( ver ) \
    ( ((const VS_VERSION_INFO_STRUCT16 *)ver)->szKey[0] >= ' ' )

#define DWORD_ALIGN( base, ptr ) \
    ( (LPBYTE)(base) + ((((LPBYTE)(ptr) - (LPBYTE)(base)) + 3) & ~3) )

#define VersionInfo16_Value( ver )  \
    DWORD_ALIGN( (ver), (ver)->szKey + strlen((ver)->szKey) + 1 )
#define VersionInfo32_Value( ver )  \
    DWORD_ALIGN( (ver), (ver)->szKey + lstrlenW((ver)->szKey) + 1 )

#define VersionInfo16_Children( ver )  \
    (const VS_VERSION_INFO_STRUCT16 *)( VersionInfo16_Value( ver ) + \
                           ( ( (ver)->wValueLength + 3 ) & ~3 ) )
#define VersionInfo32_Children( ver )  \
    (const VS_VERSION_INFO_STRUCT32 *)( VersionInfo32_Value( ver ) + \
                           ( ( (ver)->wValueLength * \
                               ((ver)->wType? 2 : 1) + 3 ) & ~3 ) )

#define VersionInfo16_Next( ver ) \
    (VS_VERSION_INFO_STRUCT16 *)( (LPBYTE)ver + (((ver)->wLength + 3) & ~3) )
#define VersionInfo32_Next( ver ) \
    (VS_VERSION_INFO_STRUCT32 *)( (LPBYTE)ver + (((ver)->wLength + 3) & ~3) )


/***********************************************************************
 * Win8 info, reported if the app doesn't provide compat GUID in the manifest and
 * doesn't have higher OS version in PE header.
 */
static const struct version_info windows8_version_info = { 6, 2, 9200 };

/***********************************************************************
 * Win8.1 info, reported if the app doesn't provide compat GUID in the manifest and
 * OS version in PE header is 8.1 or higher but below 10.
 */
static const struct version_info windows8_1_version_info = { 6, 3, 9600 };


/***********************************************************************
 * Windows versions that need compatibility GUID specified in manifest
 * in order to be reported by the APIs.
 */
static const struct
{
    struct version_info info;
    GUID guid;
} version_data[] =
{
    /* Windows 8.1 */
    {
        { 6, 3, 9600 },
        {0x1f676c76,0x80e1,0x4239,{0x95,0xbb,0x83,0xd0,0xf6,0xd0,0xda,0x78}}
    },
    /* Windows 10 */
    {
        { 10, 0, 19045 },
        {0x8e0f7a12,0xbfb3,0x4fe8,{0xb9,0xa5,0x48,0xfd,0x50,0xa1,0x5a,0x9a}}
    }
};


/******************************************************************************
 *  init_current_version
 *
 * Initialize the current_version variable.
 *
 * For compatibility, Windows 8.1 and later report Win8 version unless the app
 * has a manifest or higher OS version in the PE optional header
 * that confirms its compatibility with newer versions of Windows.
 *
 */
static RTL_OSVERSIONINFOEXW current_version;

static BOOL CALLBACK init_current_version(PINIT_ONCE init_once, PVOID parameter, PVOID *context)
{
    struct acci
    {
        DWORD ElementCount;
        COMPATIBILITY_CONTEXT_ELEMENT Elements[1];
    } *acci;
    BOOL have_os_compat_elements = FALSE;
    const struct version_info *ver;
    IMAGE_NT_HEADERS *nt;
    SIZE_T req;
    int idx;

    current_version.dwOSVersionInfoSize = sizeof(current_version);
    if (!set_ntstatus( RtlGetVersion(&current_version) )) return FALSE;

    for (idx = ARRAY_SIZE(version_data); idx--;)
        if ( current_version.dwMajorVersion >  version_data[idx].info.major ||
            (current_version.dwMajorVersion == version_data[idx].info.major &&
             current_version.dwMinorVersion >= version_data[idx].info.minor))
            break;

    if (idx < 0) return TRUE;
    ver = &windows8_version_info;

    if (RtlQueryInformationActivationContext(0, NtCurrentTeb()->Peb->ActivationContextData, NULL,
            CompatibilityInformationInActivationContext, NULL, 0, &req) != STATUS_BUFFER_TOO_SMALL
        || !req)
        goto done;

    if (!(acci = HeapAlloc(GetProcessHeap(), 0, req)))
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    if (RtlQueryInformationActivationContext(0, NtCurrentTeb()->Peb->ActivationContextData, NULL,
            CompatibilityInformationInActivationContext, acci, req, &req) == STATUS_SUCCESS)
    {
        do
        {
            DWORD i;

            for (i = 0; i < acci->ElementCount; i++)
            {
                if (acci->Elements[i].Type != ACTCTX_COMPATIBILITY_ELEMENT_TYPE_OS)
                    continue;

                have_os_compat_elements = TRUE;

                if (IsEqualGUID(&acci->Elements[i].Id, &version_data[idx].guid))
                {
                    ver = &version_data[idx].info;

                    if (ver->major == current_version.dwMajorVersion &&
                        ver->minor == current_version.dwMinorVersion)
                        ver = NULL;

                    idx = 0;  /* break from outer loop */
                    break;
                }
            }
        } while (idx--);
    }
    HeapFree(GetProcessHeap(), 0, acci);

done:
    if (!have_os_compat_elements && current_version.dwMajorVersion >= 10
            && (nt = RtlImageNtHeader(NtCurrentTeb()->Peb->ImageBaseAddress))
            && (nt->OptionalHeader.MajorOperatingSystemVersion > 6
            || (nt->OptionalHeader.MajorOperatingSystemVersion == 6
            && nt->OptionalHeader.MinorOperatingSystemVersion >= 3)))
    {
        if (current_version.dwMajorVersion > 10)
            FIXME("Unsupported current_version.dwMajorVersion %lu.\n", current_version.dwMajorVersion);

        ver = nt->OptionalHeader.MajorOperatingSystemVersion >= 10 ? NULL : &windows8_1_version_info;
    }

    if (ver)
    {
        current_version.dwMajorVersion = ver->major;
        current_version.dwMinorVersion = ver->minor;
        current_version.dwBuildNumber  = ver->build;
    }
    return TRUE;
}


/**********************************************************************
 *  find_entry_by_id
 *
 * Find an entry by id in a resource directory
 * Copied from loader/pe_resource.c
 */
static const IMAGE_RESOURCE_DIRECTORY *find_entry_by_id( const IMAGE_RESOURCE_DIRECTORY *dir,
                                                         WORD id, const void *root,
                                                         DWORD root_size )
{
    const IMAGE_RESOURCE_DIRECTORY_ENTRY *entry;
    int min, max, pos;

    entry = (const IMAGE_RESOURCE_DIRECTORY_ENTRY *)(dir + 1);
    min = dir->NumberOfNamedEntries;
    max = min + dir->NumberOfIdEntries - 1;

    if (max >= (root_size - ((INT_PTR)dir - (INT_PTR)root) - sizeof(*dir)) / sizeof(*entry))
        return NULL;

    while (min <= max)
    {
        pos = (min + max) / 2;
        if (entry[pos].Id == id)
        {
            DWORD offset = entry[pos].OffsetToDirectory;
            if (offset > root_size - sizeof(*dir)) return NULL;
            return (const IMAGE_RESOURCE_DIRECTORY *)((const char *)root + offset);
        }
        if (entry[pos].Id > id) max = pos - 1;
        else min = pos + 1;
    }
    return NULL;
}


/**********************************************************************
 *  find_entry_default
 *
 * Find a default entry in a resource directory
 * Copied from loader/pe_resource.c
 */
static const IMAGE_RESOURCE_DIRECTORY *find_entry_default( const IMAGE_RESOURCE_DIRECTORY *dir,
                                                           const void *root )
{
    const IMAGE_RESOURCE_DIRECTORY_ENTRY *entry;

    entry = (const IMAGE_RESOURCE_DIRECTORY_ENTRY *)(dir + 1);
    return (const IMAGE_RESOURCE_DIRECTORY *)((const char *)root + entry->OffsetToDirectory);
}


/**********************************************************************
 *  push_language
 *
 * push a language onto the list of languages to try
 */
static inline int push_language( WORD *list, int pos, WORD lang )
{
    int i;
    for (i = 0; i < pos; i++) if (list[i] == lang) return pos;
    list[pos++] = lang;
    return pos;
}


/**********************************************************************
 *  find_entry_language
 */
static const IMAGE_RESOURCE_DIRECTORY *find_entry_language( const IMAGE_RESOURCE_DIRECTORY *dir,
                                                            const void *root, DWORD root_size,
                                                            DWORD flags )
{
    const IMAGE_RESOURCE_DIRECTORY *ret;
    WORD list[9];
    int i, pos = 0;

    if (flags & FILE_VER_GET_LOCALISED)
    {
        /* cf. LdrFindResource_U */
        pos = push_language( list, pos, MAKELANGID( LANG_NEUTRAL, SUBLANG_NEUTRAL ) );
        pos = push_language( list, pos, LANGIDFROMLCID( NtCurrentTeb()->CurrentLocale ) );
        pos = push_language( list, pos, GetUserDefaultLangID() );
        pos = push_language( list, pos, MAKELANGID( PRIMARYLANGID(GetUserDefaultLangID()), SUBLANG_NEUTRAL ));
        pos = push_language( list, pos, MAKELANGID( PRIMARYLANGID(GetUserDefaultLangID()), SUBLANG_DEFAULT ));
        pos = push_language( list, pos, GetSystemDefaultLangID() );
        pos = push_language( list, pos, MAKELANGID( PRIMARYLANGID(GetSystemDefaultLangID()), SUBLANG_NEUTRAL ));
        pos = push_language( list, pos, MAKELANGID( PRIMARYLANGID(GetSystemDefaultLangID()), SUBLANG_DEFAULT ));
        pos = push_language( list, pos, MAKELANGID( LANG_ENGLISH, SUBLANG_DEFAULT ) );
    }
    else
    {
        /* FIXME: resolve LN file here */
        pos = push_language( list, pos, MAKELANGID( LANG_ENGLISH, SUBLANG_DEFAULT ) );
    }

    for (i = 0; i < pos; i++) if ((ret = find_entry_by_id( dir, list[i], root, root_size ))) return ret;
    return find_entry_default( dir, root );
}


static DWORD read_data( HANDLE handle, DWORD offset, void *data, DWORD len )
{
    DWORD res;

    SetFilePointer( handle, offset, NULL, FILE_BEGIN );
    if (!ReadFile( handle, data, len, &res, NULL )) res = 0;
    return res;
}

/***********************************************************************
 *           find_ne_resource         [internal]
 */
static BOOL find_ne_resource( HANDLE handle, DWORD *resLen, DWORD *resOff )
{
    const WORD typeid = VS_FILE_INFO | 0x8000;
    const WORD resid = VS_VERSION_INFO | 0x8000;
    IMAGE_OS2_HEADER nehd;
    NE_TYPEINFO *typeInfo;
    NE_NAMEINFO *nameInfo;
    DWORD nehdoffset = *resOff;
    LPBYTE resTab;
    DWORD resTabSize;
    int count;

    /* Read in NE header */
    if (read_data( handle, nehdoffset, &nehd, sizeof(nehd) ) != sizeof(nehd)) return FALSE;

    resTabSize = nehd.ne_restab - nehd.ne_rsrctab;
    if ( !resTabSize )
    {
        TRACE("No resources in NE dll\n" );
        return FALSE;
    }

    /* Read in resource table */
    resTab = HeapAlloc( GetProcessHeap(), 0, resTabSize );
    if ( !resTab ) return FALSE;

    if (read_data( handle, nehd.ne_rsrctab + nehdoffset, resTab, resTabSize ) != resTabSize)
    {
        HeapFree( GetProcessHeap(), 0, resTab );
        return FALSE;
    }

    /* Find resource */
    typeInfo = (NE_TYPEINFO *)(resTab + 2);
    while (typeInfo->type_id)
    {
        if (typeInfo->type_id == typeid) goto found_type;
        typeInfo = (NE_TYPEINFO *)((char *)(typeInfo + 1) +
                                   typeInfo->count * sizeof(NE_NAMEINFO));
    }
    TRACE("No typeid entry found\n" );
    HeapFree( GetProcessHeap(), 0, resTab );
    return FALSE;

 found_type:
    nameInfo = (NE_NAMEINFO *)(typeInfo + 1);

    for (count = typeInfo->count; count > 0; count--, nameInfo++)
        if (nameInfo->id == resid) goto found_name;

    TRACE("No resid entry found\n" );
    HeapFree( GetProcessHeap(), 0, resTab );
    return FALSE;

 found_name:
    /* Return resource data */
    *resLen = nameInfo->length << *(WORD *)resTab;
    *resOff = nameInfo->offset << *(WORD *)resTab;

    HeapFree( GetProcessHeap(), 0, resTab );
    return TRUE;
}

/***********************************************************************
 *           find_pe_resource         [internal]
 */
static BOOL find_pe_resource( HANDLE handle, DWORD *resLen, DWORD *resOff, DWORD flags )
{
    union
    {
        IMAGE_NT_HEADERS32 nt32;
        IMAGE_NT_HEADERS64 nt64;
    } pehd;
    DWORD pehdoffset = *resOff;
    PIMAGE_DATA_DIRECTORY resDataDir;
    PIMAGE_SECTION_HEADER sections;
    LPBYTE resSection;
    DWORD len, section_size, data_size, resDirSize;
    const void *resDir;
    const IMAGE_RESOURCE_DIRECTORY *resPtr;
    const IMAGE_RESOURCE_DATA_ENTRY *resData;
    int i, nSections;
    BOOL ret = FALSE;

    /* Read in PE header */
    len = read_data( handle, pehdoffset, &pehd, sizeof(pehd) );
    if (len < sizeof(pehd.nt32.FileHeader)) return FALSE;
    if (len < sizeof(pehd)) memset( (char *)&pehd + len, 0, sizeof(pehd) - len );

    switch (pehd.nt32.OptionalHeader.Magic)
    {
    case IMAGE_NT_OPTIONAL_HDR32_MAGIC:
        resDataDir = pehd.nt32.OptionalHeader.DataDirectory + IMAGE_DIRECTORY_ENTRY_RESOURCE;
        break;
    case IMAGE_NT_OPTIONAL_HDR64_MAGIC:
        resDataDir = pehd.nt64.OptionalHeader.DataDirectory + IMAGE_DIRECTORY_ENTRY_RESOURCE;
        break;
    default:
        return FALSE;
    }

    if ( !resDataDir->Size )
    {
        TRACE("No resources in PE dll\n" );
        return FALSE;
    }

    /* Read in section table */
    nSections = pehd.nt32.FileHeader.NumberOfSections;
    sections = HeapAlloc( GetProcessHeap(), 0,
                          nSections * sizeof(IMAGE_SECTION_HEADER) );
    if ( !sections ) return FALSE;

    len = FIELD_OFFSET( IMAGE_NT_HEADERS32, OptionalHeader ) + pehd.nt32.FileHeader.SizeOfOptionalHeader;
    if (read_data( handle, pehdoffset + len, sections, nSections * sizeof(IMAGE_SECTION_HEADER) ) !=
        nSections * sizeof(IMAGE_SECTION_HEADER))
    {
        HeapFree( GetProcessHeap(), 0, sections );
        return FALSE;
    }

    /* Find resource section */
    for ( i = 0; i < nSections; i++ )
        if (    resDataDir->VirtualAddress >= sections[i].VirtualAddress
             && resDataDir->VirtualAddress <  sections[i].VirtualAddress +
                                              sections[i].SizeOfRawData )
            break;

    if ( i == nSections )
    {
        HeapFree( GetProcessHeap(), 0, sections );
        TRACE("Couldn't find resource section\n" );
        return FALSE;
    }

    /* Read in resource section */
    data_size = sections[i].SizeOfRawData;
    section_size = max( data_size, sections[i].Misc.VirtualSize );
    resSection = HeapAlloc( GetProcessHeap(), 0, section_size );
    if ( !resSection )
    {
        HeapFree( GetProcessHeap(), 0, sections );
        return FALSE;
    }

    if (read_data( handle, sections[i].PointerToRawData, resSection, data_size ) != data_size) goto done;
    if (data_size < section_size) memset( (char *)resSection + data_size, 0, section_size - data_size );

    /* Find resource */
    resDir = resSection + (resDataDir->VirtualAddress - sections[i].VirtualAddress);
    resDirSize = section_size - (resDataDir->VirtualAddress - sections[i].VirtualAddress);

    resPtr = resDir;
    resPtr = find_entry_by_id( resPtr, VS_FILE_INFO, resDir, resDirSize );
    if ( !resPtr )
    {
        TRACE("No typeid entry found\n" );
        goto done;
    }
    resPtr = find_entry_by_id( resPtr, VS_VERSION_INFO, resDir, resDirSize );
    if ( !resPtr )
    {
        TRACE("No resid entry found\n" );
        goto done;
    }
    resPtr = find_entry_language( resPtr, resDir, resDirSize, flags );
    if ( !resPtr )
    {
        TRACE("No default language entry found\n" );
        goto done;
    }

    /* Find resource data section */
    resData = (const IMAGE_RESOURCE_DATA_ENTRY*)resPtr;
    for ( i = 0; i < nSections; i++ )
        if (    resData->OffsetToData >= sections[i].VirtualAddress
             && resData->OffsetToData <  sections[i].VirtualAddress +
                                         sections[i].SizeOfRawData )
            break;

    if ( i == nSections )
    {
        TRACE("Couldn't find resource data section\n" );
        goto done;
    }

    /* Return resource data */
    *resLen = resData->Size;
    *resOff = resData->OffsetToData - sections[i].VirtualAddress + sections[i].PointerToRawData;
    ret = TRUE;

 done:
    HeapFree( GetProcessHeap(), 0, resSection );
    HeapFree( GetProcessHeap(), 0, sections );
    return ret;
}


/***********************************************************************
 *           find_version_resource         [internal]
 */
static DWORD find_version_resource( HANDLE handle, DWORD *reslen, DWORD *offset, DWORD flags )
{
    IMAGE_DOS_HEADER mzh;
    WORD magic;

    if (read_data( handle, 0, &mzh, sizeof(mzh) ) != sizeof(mzh)) return 0;
    if (mzh.e_magic != IMAGE_DOS_SIGNATURE) return 0;

    if (read_data( handle, mzh.e_lfanew, &magic, sizeof(magic) ) != sizeof(magic)) return 0;
    *offset = mzh.e_lfanew;

    switch (magic)
    {
    case IMAGE_OS2_SIGNATURE:
        if (!find_ne_resource( handle, reslen, offset )) magic = 0;
        break;
    case IMAGE_NT_SIGNATURE:
        if (!find_pe_resource( handle, reslen, offset, flags )) magic = 0;
        break;
    }
    WARN( "Can't handle %04x files.\n", magic );
    return magic;
}

/******************************************************************************
 *   This function will print via standard TRACE, debug info regarding
 *   the file info structure vffi.
 */
static void print_vffi_debug(const VS_FIXEDFILEINFO *vffi)
{
    BOOL    versioned_printer = FALSE;

    if((vffi->dwFileType == VFT_DLL) || (vffi->dwFileType == VFT_DRV))
    {
        if(vffi->dwFileSubtype == VFT2_DRV_VERSIONED_PRINTER)
            /* this is documented for newer w2k Drivers and up */
            versioned_printer = TRUE;
        else if( (vffi->dwFileSubtype == VFT2_DRV_PRINTER) &&
                 (vffi->dwFileVersionMS != vffi->dwProductVersionMS) &&
                 (vffi->dwFileVersionMS > 0) &&
                 (vffi->dwFileVersionMS <= 3) )
            /* found this on NT 3.51, NT4.0 and old w2k Drivers */
            versioned_printer = TRUE;
    }

    TRACE("structversion=%u.%u, ",
            HIWORD(vffi->dwStrucVersion),LOWORD(vffi->dwStrucVersion));
    if(versioned_printer)
    {
        WORD mode = LOWORD(vffi->dwFileVersionMS);
        WORD ver_rev = HIWORD(vffi->dwFileVersionLS);
        TRACE("fileversion=%lu.%u.%u.%u (%s.major.minor.release), ",
            (vffi->dwFileVersionMS),
            HIBYTE(ver_rev), LOBYTE(ver_rev), LOWORD(vffi->dwFileVersionLS),
            (mode == 3) ? "Usermode" : ((mode <= 2) ? "Kernelmode" : "?") );
    }
    else
    {
        TRACE("fileversion=%u.%u.%u.%u, ",
            HIWORD(vffi->dwFileVersionMS),LOWORD(vffi->dwFileVersionMS),
            HIWORD(vffi->dwFileVersionLS),LOWORD(vffi->dwFileVersionLS));
    }
    TRACE("productversion=%u.%u.%u.%u\n",
          HIWORD(vffi->dwProductVersionMS),LOWORD(vffi->dwProductVersionMS),
          HIWORD(vffi->dwProductVersionLS),LOWORD(vffi->dwProductVersionLS));

    TRACE("flagmask=0x%lx, flags=0x%lx %s%s%s%s%s%s\n",
          vffi->dwFileFlagsMask, vffi->dwFileFlags,
          (vffi->dwFileFlags & VS_FF_DEBUG) ? "DEBUG," : "",
          (vffi->dwFileFlags & VS_FF_PRERELEASE) ? "PRERELEASE," : "",
          (vffi->dwFileFlags & VS_FF_PATCHED) ? "PATCHED," : "",
          (vffi->dwFileFlags & VS_FF_PRIVATEBUILD) ? "PRIVATEBUILD," : "",
          (vffi->dwFileFlags & VS_FF_INFOINFERRED) ? "INFOINFERRED," : "",
          (vffi->dwFileFlags & VS_FF_SPECIALBUILD) ? "SPECIALBUILD," : "");

    TRACE("(");

    TRACE("OS=0x%x.0x%x ", HIWORD(vffi->dwFileOS), LOWORD(vffi->dwFileOS));

    switch (vffi->dwFileOS&0xFFFF0000)
    {
    case VOS_DOS:TRACE("DOS,");break;
    case VOS_OS216:TRACE("OS/2-16,");break;
    case VOS_OS232:TRACE("OS/2-32,");break;
    case VOS_NT:TRACE("NT,");break;
    case VOS_UNKNOWN:
    default:
        TRACE("UNKNOWN(0x%lx),",vffi->dwFileOS&0xFFFF0000);break;
    }

    switch (LOWORD(vffi->dwFileOS))
    {
    case VOS__BASE:TRACE("BASE");break;
    case VOS__WINDOWS16:TRACE("WIN16");break;
    case VOS__WINDOWS32:TRACE("WIN32");break;
    case VOS__PM16:TRACE("PM16");break;
    case VOS__PM32:TRACE("PM32");break;
    default:
        TRACE("UNKNOWN(0x%x)",LOWORD(vffi->dwFileOS));break;
    }

    TRACE(")\n");

    switch (vffi->dwFileType)
    {
    case VFT_APP:TRACE("filetype=APP");break;
    case VFT_DLL:
        TRACE("filetype=DLL");
        if(vffi->dwFileSubtype != 0)
        {
            if(versioned_printer) /* NT3.x/NT4.0 or old w2k Driver  */
                TRACE(",PRINTER");
            TRACE(" (subtype=0x%lx)", vffi->dwFileSubtype);
        }
        break;
    case VFT_DRV:
        TRACE("filetype=DRV,");
        switch(vffi->dwFileSubtype)
        {
        case VFT2_DRV_PRINTER:TRACE("PRINTER");break;
        case VFT2_DRV_KEYBOARD:TRACE("KEYBOARD");break;
        case VFT2_DRV_LANGUAGE:TRACE("LANGUAGE");break;
        case VFT2_DRV_DISPLAY:TRACE("DISPLAY");break;
        case VFT2_DRV_MOUSE:TRACE("MOUSE");break;
        case VFT2_DRV_NETWORK:TRACE("NETWORK");break;
        case VFT2_DRV_SYSTEM:TRACE("SYSTEM");break;
        case VFT2_DRV_INSTALLABLE:TRACE("INSTALLABLE");break;
        case VFT2_DRV_SOUND:TRACE("SOUND");break;
        case VFT2_DRV_COMM:TRACE("COMM");break;
        case VFT2_DRV_INPUTMETHOD:TRACE("INPUTMETHOD");break;
        case VFT2_DRV_VERSIONED_PRINTER:TRACE("VERSIONED_PRINTER");break;
        case VFT2_UNKNOWN:
        default:
            TRACE("UNKNOWN(0x%lx)",vffi->dwFileSubtype);break;
        }
        break;
    case VFT_FONT:
        TRACE("filetype=FONT,");
        switch (vffi->dwFileSubtype)
        {
        case VFT2_FONT_RASTER:TRACE("RASTER");break;
        case VFT2_FONT_VECTOR:TRACE("VECTOR");break;
        case VFT2_FONT_TRUETYPE:TRACE("TRUETYPE");break;
        default:TRACE("UNKNOWN(0x%lx)",vffi->dwFileSubtype);break;
        }
        break;
    case VFT_VXD:TRACE("filetype=VXD");break;
    case VFT_STATIC_LIB:TRACE("filetype=STATIC_LIB");break;
    case VFT_UNKNOWN:
    default:
        TRACE("filetype=Unknown(0x%lx)",vffi->dwFileType);break;
    }

    TRACE("\n");
    TRACE("filedate=0x%lx.0x%lx\n",vffi->dwFileDateMS,vffi->dwFileDateLS);
}

/***********************************************************************
 *           GetFileVersionInfoSizeW         (kernelbase.@)
 */
DWORD WINAPI GetFileVersionInfoSizeW( LPCWSTR filename, LPDWORD handle )
{
    return GetFileVersionInfoSizeExW( FILE_VER_GET_LOCALISED, filename, handle );
}

/***********************************************************************
 *           GetFileVersionInfoSizeA         (kernelbase.@)
 */
DWORD WINAPI GetFileVersionInfoSizeA( LPCSTR filename, LPDWORD handle )
{
    return GetFileVersionInfoSizeExA( FILE_VER_GET_LOCALISED, filename, handle );
}

/******************************************************************************
 *           GetFileVersionInfoSizeExW       (kernelbase.@)
 */
DWORD WINAPI GetFileVersionInfoSizeExW( DWORD flags, LPCWSTR filename, LPDWORD ret_handle )
{
    DWORD len, offset, magic = 1;
    HMODULE hModule;

    TRACE("(0x%lx,%s,%p)\n", flags, debugstr_w(filename), ret_handle );

    if (ret_handle) *ret_handle = 0;

    if (!filename)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    if (!*filename)
    {
        SetLastError(ERROR_BAD_PATHNAME);
        return 0;
    }
    if (flags & ~FILE_VER_GET_LOCALISED)
        FIXME("flags 0x%lx ignored\n", flags & ~FILE_VER_GET_LOCALISED);

    if ((hModule = LoadLibraryExW( filename, 0, LOAD_LIBRARY_AS_IMAGE_RESOURCE )))
    {
        HRSRC hRsrc = NULL;
        if (!(flags & FILE_VER_GET_LOCALISED))
        {
            LANGID english = MAKELANGID( LANG_ENGLISH, SUBLANG_DEFAULT );
            hRsrc = FindResourceExW( hModule, (LPWSTR)VS_FILE_INFO,
                                     MAKEINTRESOURCEW(VS_VERSION_INFO), english );
        }
        if (!hRsrc)
            hRsrc = FindResourceW( hModule, MAKEINTRESOURCEW(VS_VERSION_INFO),
                                   (LPWSTR)VS_FILE_INFO );
        if (hRsrc)
        {
            magic = IMAGE_NT_SIGNATURE;
            len = SizeofResource( hModule, hRsrc );
        }
        FreeLibrary( hModule );
    }
    else
    {
        HANDLE handle = CreateFileW( filename, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                     NULL, OPEN_EXISTING, 0, 0 );
        if (handle == INVALID_HANDLE_VALUE) return 0;
        magic = find_version_resource( handle, &len, &offset, flags );
        CloseHandle( handle );
    }

    switch (magic)
    {
    case IMAGE_OS2_SIGNATURE:
        /* We have a 16bit resource.
         *
         * XP/W2K/W2K3 uses a buffer which is more than the actual needed space:
         *
         * (info->wLength - sizeof(VS_FIXEDFILEINFO)) * 4
         *
         * This extra buffer is used for ANSI to Unicode conversions in W-Calls.
         * info->wLength should be the same as len. Currently it isn't but that
         * doesn't seem to be a problem (len is bigger than info->wLength).
         */
        SetLastError(0);
        return (len - sizeof(VS_FIXEDFILEINFO)) * 4;

    case IMAGE_NT_SIGNATURE:
        /* We have a 32bit resource.
         *
         * XP/W2K/W2K3 uses a buffer which is 2 times the actual needed space + 4 bytes "FE2X"
         * This extra buffer is used for Unicode to ANSI conversions in A-Calls
         */
        SetLastError(0);
        return (len * 2) + 4;

    default:
        if (GetVersion() & 0x80000000) /* Windows 95/98 */
            SetLastError(ERROR_FILE_NOT_FOUND);
        else
            SetLastError(ERROR_RESOURCE_DATA_NOT_FOUND);
        return 0;
    }
}

/******************************************************************************
 *           GetFileVersionInfoSizeExA       (kernelbase.@)
 */
DWORD WINAPI GetFileVersionInfoSizeExA( DWORD flags, LPCSTR filename, LPDWORD handle )
{
    UNICODE_STRING filenameW;
    DWORD retval;

    TRACE("(0x%lx,%s,%p)\n", flags, debugstr_a(filename), handle );

    if(filename)
        RtlCreateUnicodeStringFromAsciiz(&filenameW, filename);
    else
        filenameW.Buffer = NULL;

    retval = GetFileVersionInfoSizeExW(flags, filenameW.Buffer, handle);

    RtlFreeUnicodeString(&filenameW);

    return retval;
}

/***********************************************************************
 *           GetFileVersionInfoExW           (kernelbase.@)
 */
BOOL WINAPI GetFileVersionInfoExW( DWORD flags, LPCWSTR filename, DWORD ignored, DWORD datasize, LPVOID data )
{
    static const char signature[4] = "FE2X";
    DWORD len, offset, magic = 1;
    HMODULE hModule;
    VS_VERSION_INFO_STRUCT32* vvis = data;

    TRACE("(0x%lx,%s,%ld,size=%ld,data=%p)\n",
          flags, debugstr_w(filename), ignored, datasize, data );

    if (!data)
    {
        SetLastError(ERROR_INVALID_DATA);
        return FALSE;
    }
    if (flags & ~FILE_VER_GET_LOCALISED)
        FIXME("flags 0x%lx ignored\n", flags & ~FILE_VER_GET_LOCALISED);

    if ((hModule = LoadLibraryExW( filename, 0, LOAD_LIBRARY_AS_IMAGE_RESOURCE )))
    {
        HRSRC hRsrc = NULL;
        if (!(flags & FILE_VER_GET_LOCALISED))
        {
            LANGID english = MAKELANGID( LANG_ENGLISH, SUBLANG_DEFAULT );
            hRsrc = FindResourceExW( hModule, (LPWSTR)VS_FILE_INFO,
                                     MAKEINTRESOURCEW(VS_VERSION_INFO), english );
        }
        if (!hRsrc)
            hRsrc = FindResourceW( hModule, MAKEINTRESOURCEW(VS_VERSION_INFO),
                                   (LPWSTR)VS_FILE_INFO );
        if (hRsrc)
        {
            HGLOBAL hMem = LoadResource( hModule, hRsrc );
            magic = IMAGE_NT_SIGNATURE;
            len = min( SizeofResource(hModule, hRsrc), datasize );
            memcpy( data, LockResource( hMem ), len );
            FreeResource( hMem );
        }
        FreeLibrary( hModule );
    }
    else
    {
        HANDLE handle = CreateFileW( filename, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                     NULL, OPEN_EXISTING, 0, 0 );
        if (handle == INVALID_HANDLE_VALUE) return 0;
        if ((magic = find_version_resource( handle, &len, &offset, flags )))
            len = read_data( handle, offset, data, min( len, datasize ));
        CloseHandle( handle );
    }

    switch (magic)
    {
    case IMAGE_OS2_SIGNATURE:
        /* We have a 16bit resource. */
        if (TRACE_ON(ver))
            print_vffi_debug( (VS_FIXEDFILEINFO *)VersionInfo16_Value( (VS_VERSION_INFO_STRUCT16 *)data ));
        SetLastError(0);
        return TRUE;

    case IMAGE_NT_SIGNATURE:
        /* We have a 32bit resource.
         *
         * XP/W2K/W2K3 uses a buffer which is 2 times the actual needed space + 4 bytes "FE2X"
         * This extra buffer is used for Unicode to ANSI conversions in A-Calls
         */
        len = vvis->wLength + sizeof(signature);
        if (datasize >= len) memcpy( (char*)data + vvis->wLength, signature, sizeof(signature) );
        if (TRACE_ON(ver))
            print_vffi_debug( (VS_FIXEDFILEINFO *)VersionInfo32_Value( vvis ));
        SetLastError(0);
        return TRUE;

    default:
        SetLastError( ERROR_RESOURCE_DATA_NOT_FOUND );
        return FALSE;
    }
}

/***********************************************************************
 *           GetFileVersionInfoExA           (kernelbase.@)
 */
BOOL WINAPI GetFileVersionInfoExA( DWORD flags, LPCSTR filename, DWORD handle, DWORD datasize, LPVOID data )
{
    UNICODE_STRING filenameW;
    BOOL retval;

    TRACE("(0x%lx,%s,%ld,size=%ld,data=%p)\n",
          flags, debugstr_a(filename), handle, datasize, data );

    if(filename)
        RtlCreateUnicodeStringFromAsciiz(&filenameW, filename);
    else
        filenameW.Buffer = NULL;

    retval = GetFileVersionInfoExW(flags, filenameW.Buffer, handle, datasize, data);

    RtlFreeUnicodeString(&filenameW);

    return retval;
}

/***********************************************************************
 *           GetFileVersionInfoW             (kernelbase.@)
 */
BOOL WINAPI GetFileVersionInfoW( LPCWSTR filename, DWORD handle, DWORD datasize, LPVOID data )
{
    return GetFileVersionInfoExW(FILE_VER_GET_LOCALISED, filename, handle, datasize, data);
}

/***********************************************************************
 *           GetFileVersionInfoA             (kernelbase.@)
 */
BOOL WINAPI GetFileVersionInfoA( LPCSTR filename, DWORD handle, DWORD datasize, LPVOID data )
{
    return GetFileVersionInfoExA(FILE_VER_GET_LOCALISED, filename, handle, datasize, data);
}

/***********************************************************************
 *           VersionInfo16_FindChild             [internal]
 */
static const VS_VERSION_INFO_STRUCT16 *VersionInfo16_FindChild( const VS_VERSION_INFO_STRUCT16 *info,
                                                                LPCSTR key, UINT len )
{
    const VS_VERSION_INFO_STRUCT16 *child = VersionInfo16_Children( info );

    while ((char *)child < (char *)info + info->wLength )
    {
        if (!strnicmp( child->szKey, key, len ) && !child->szKey[len])
            return child;

        if (!(child->wLength)) return NULL;
        child = VersionInfo16_Next( child );
    }

    return NULL;
}

/***********************************************************************
 *           VersionInfo32_FindChild             [internal]
 */
static const VS_VERSION_INFO_STRUCT32 *VersionInfo32_FindChild( const VS_VERSION_INFO_STRUCT32 *info,
                                                                LPCWSTR key, UINT len )
{
    const VS_VERSION_INFO_STRUCT32 *child = VersionInfo32_Children( info );

    while ((char *)child < (char *)info + info->wLength )
    {
        if (!wcsnicmp( child->szKey, key, len ) && !child->szKey[len])
            return child;

        if (!(child->wLength)) return NULL;
        child = VersionInfo32_Next( child );
    }

    return NULL;
}

/***********************************************************************
 *           VersionInfo16_QueryValue              [internal]
 *
 *    Gets a value from a 16-bit NE resource
 */
static BOOL VersionInfo16_QueryValue( const VS_VERSION_INFO_STRUCT16 *info, LPCSTR lpSubBlock,
                               LPVOID *lplpBuffer, UINT *puLen )
{
    while ( *lpSubBlock )
    {
        /* Find next path component */
        LPCSTR lpNextSlash;
        for ( lpNextSlash = lpSubBlock; *lpNextSlash; lpNextSlash++ )
            if ( *lpNextSlash == '\\' )
                break;

        /* Skip empty components */
        if ( lpNextSlash == lpSubBlock )
        {
            lpSubBlock++;
            continue;
        }

        /* We have a non-empty component: search info for key */
        info = VersionInfo16_FindChild( info, lpSubBlock, lpNextSlash-lpSubBlock );
        if ( !info )
        {
            if (puLen) *puLen = 0 ;
            SetLastError( ERROR_RESOURCE_TYPE_NOT_FOUND );
            return FALSE;
        }

        /* Skip path component */
        lpSubBlock = lpNextSlash;
    }

    /* Return value */
    *lplpBuffer = VersionInfo16_Value( info );
    if (puLen)
        *puLen = info->wValueLength;

    return TRUE;
}

/***********************************************************************
 *           VersionInfo32_QueryValue              [internal]
 *
 *    Gets a value from a 32-bit PE resource
 */
static BOOL VersionInfo32_QueryValue( const VS_VERSION_INFO_STRUCT32 *info, LPCWSTR lpSubBlock,
                                      LPVOID *lplpBuffer, UINT *puLen, BOOL *pbText )
{
    PVOID ptr;
    TRACE("lpSubBlock : (%s)\n", debugstr_w(lpSubBlock));

    while ( *lpSubBlock )
    {
        /* Find next path component */
        LPCWSTR lpNextSlash;
        for ( lpNextSlash = lpSubBlock; *lpNextSlash; lpNextSlash++ )
            if ( *lpNextSlash == '\\' )
                break;

        /* Skip empty components */
        if ( lpNextSlash == lpSubBlock )
        {
            lpSubBlock++;
            continue;
        }

        /* We have a non-empty component: search info for key */
        info = VersionInfo32_FindChild( info, lpSubBlock, lpNextSlash-lpSubBlock );
        if ( !info )
        {
            if (puLen) *puLen = 0 ;
            SetLastError( ERROR_RESOURCE_TYPE_NOT_FOUND );
            return FALSE;
        }

        /* Skip path component */
        lpSubBlock = lpNextSlash;
    }

    /* Return value */
    ptr = VersionInfo32_Value(info);
    if ((PBYTE)ptr >= ((PBYTE)info + info->wLength))  /* empty value */
        ptr = (WCHAR*)info->szKey + wcslen(info->szKey);

    *lplpBuffer = ptr;
    if (puLen)
        *puLen = info->wValueLength;
    if (pbText)
        *pbText = info->wType;

    return TRUE;
}

/***********************************************************************
 *           VerQueryValueA              (kernelbase.@)
 */
BOOL WINAPI VerQueryValueA( LPCVOID pBlock, LPCSTR lpSubBlock,
                               LPVOID *lplpBuffer, PUINT puLen )
{
    static const char rootA[] = "\\";
    const VS_VERSION_INFO_STRUCT16 *info = pBlock;

    TRACE("(%p,%s,%p,%p)\n",
                pBlock, debugstr_a(lpSubBlock), lplpBuffer, puLen );

     if (!pBlock)
        return FALSE;

    if (lpSubBlock == NULL || lpSubBlock[0] == '\0')
        lpSubBlock = rootA;

    if ( !VersionInfoIs16( info ) )
    {
        BOOL ret, isText;
        INT len;
        LPWSTR lpSubBlockW;
        UINT value_len;

        len  = MultiByteToWideChar(CP_ACP, 0, lpSubBlock, -1, NULL, 0);
        lpSubBlockW = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));

        if (!lpSubBlockW)
            return FALSE;

        MultiByteToWideChar(CP_ACP, 0, lpSubBlock, -1, lpSubBlockW, len);

        ret = VersionInfo32_QueryValue(pBlock, lpSubBlockW, lplpBuffer, &value_len, &isText);
        if (puLen) *puLen = value_len;

        HeapFree(GetProcessHeap(), 0, lpSubBlockW);

        if (ret && isText)
        {
            /* Set lpBuffer so it points to the 'empty' area where we store
             * the converted strings
             */
            LPSTR lpBufferA = (LPSTR)pBlock + info->wLength + 4;
            DWORD pos = (LPCSTR)*lplpBuffer - (LPCSTR)pBlock;
            len = WideCharToMultiByte(CP_ACP, 0, *lplpBuffer, value_len,
                                      lpBufferA + pos, info->wLength - pos, NULL, NULL);
            *lplpBuffer = lpBufferA + pos;
            if (puLen) *puLen = len;
        }
        return ret;
    }

    return VersionInfo16_QueryValue(info, lpSubBlock, lplpBuffer, puLen);
}

/***********************************************************************
 *           VerQueryValueW              (kernelbase.@)
 */
BOOL WINAPI VerQueryValueW( LPCVOID pBlock, LPCWSTR lpSubBlock,
                               LPVOID *lplpBuffer, PUINT puLen )
{
    const VS_VERSION_INFO_STRUCT32 *info = pBlock;

    TRACE("(%p,%s,%p,%p)\n",
                pBlock, debugstr_w(lpSubBlock), lplpBuffer, puLen );

    if (!pBlock)
        return FALSE;

    if (!lpSubBlock || !lpSubBlock[0])
        lpSubBlock = L"\\";

    if ( VersionInfoIs16( info ) )
    {
        BOOL ret;
        int len;
        LPSTR lpSubBlockA;

        len = WideCharToMultiByte(CP_ACP, 0, lpSubBlock, -1, NULL, 0, NULL, NULL);
        lpSubBlockA = HeapAlloc(GetProcessHeap(), 0, len * sizeof(char));

        if (!lpSubBlockA)
            return FALSE;

        WideCharToMultiByte(CP_ACP, 0, lpSubBlock, -1, lpSubBlockA, len, NULL, NULL);

        ret = VersionInfo16_QueryValue(pBlock, lpSubBlockA, lplpBuffer, puLen);

        HeapFree(GetProcessHeap(), 0, lpSubBlockA);

        if (ret && wcscmp( lpSubBlock, L"\\" ) && wcsicmp( lpSubBlock, L"\\VarFileInfo\\Translation" ))
        {
            /* Set lpBuffer so it points to the 'empty' area where we store
             * the converted strings
             */
            LPWSTR lpBufferW = (LPWSTR)((LPSTR)pBlock + info->wLength);
            DWORD pos = (LPCSTR)*lplpBuffer - (LPCSTR)pBlock;
            DWORD max = (info->wLength - sizeof(VS_FIXEDFILEINFO)) * 4 - info->wLength;

            len = MultiByteToWideChar(CP_ACP, 0, *lplpBuffer, -1,
                                      lpBufferW + pos, max/sizeof(WCHAR) - pos );
            *lplpBuffer = lpBufferW + pos;
            if (puLen) *puLen = len;
        }
        return ret;
    }

    return VersionInfo32_QueryValue(info, lpSubBlock, lplpBuffer, puLen, NULL);
}


/******************************************************************************
 *   file_existsA
 */
static BOOL file_existsA( char const * path, char const * file, BOOL excl )
{
    DWORD sharing = excl ? 0 : FILE_SHARE_READ | FILE_SHARE_WRITE;
    char filename[MAX_PATH];
    int len;
    HANDLE handle;

    if (path)
    {
        strcpy( filename, path );
        len = strlen(filename);
        if (len && filename[len - 1] != '\\') strcat( filename, "\\" );
        strcat( filename, file );
    }
    else if (!SearchPathA( NULL, file, NULL, MAX_PATH, filename, NULL )) return FALSE;

    handle = CreateFileA( filename, 0, sharing, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0 );
    if (handle == INVALID_HANDLE_VALUE) return FALSE;
    CloseHandle( handle );
    return TRUE;
}

/******************************************************************************
 *   file_existsW
 */
static BOOL file_existsW( const WCHAR *path, const WCHAR *file, BOOL excl )
{
    DWORD sharing = excl ? 0 : FILE_SHARE_READ | FILE_SHARE_WRITE;
    WCHAR filename[MAX_PATH];
    int len;
    HANDLE handle;

    if (path)
    {
        lstrcpyW( filename, path );
        len = lstrlenW(filename);
        if (len && filename[len - 1] != '\\') lstrcatW( filename, L"\\" );
        lstrcatW( filename, file );
    }
    else if (!SearchPathW( NULL, file, NULL, MAX_PATH, filename, NULL )) return FALSE;

    handle = CreateFileW( filename, 0, sharing, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0 );
    if (handle == INVALID_HANDLE_VALUE) return FALSE;
    CloseHandle( handle );
    return TRUE;
}

/*****************************************************************************
 *   VerFindFileA (kernelbase.@)
 *
 *   Determines where to install a file based on whether it locates another
 *   version of the file in the system.  The values VerFindFile returns are
 *   used in a subsequent call to the VerInstallFile function.
 */
DWORD WINAPI VerFindFileA( DWORD flags, LPCSTR filename, LPCSTR win_dir, LPCSTR app_dir,
                           LPSTR cur_dir, PUINT curdir_len, LPSTR dest, PUINT dest_len )
{
    DWORD  retval = 0;
    const char *curDir;
    const char *destDir;
    char winDir[MAX_PATH], systemDir[MAX_PATH];

    TRACE("flags = %lx filename=%s windir=%s appdir=%s curdirlen=%p(%u) destdirlen=%p(%u)\n",
          flags, debugstr_a(filename), debugstr_a(win_dir), debugstr_a(app_dir),
          curdir_len, curdir_len ? *curdir_len : 0, dest_len, dest_len ? *dest_len : 0 );

    /* Figure out where the file should go; shared files default to the
       system directory */

    GetSystemDirectoryA(systemDir, sizeof(systemDir));
    curDir = "";

    if(flags & VFFF_ISSHAREDFILE)
    {
        destDir = systemDir;
        /* Were we given a filename?  If so, try to find the file. */
        if(filename)
        {
            if(file_existsA(destDir, filename, FALSE)) curDir = destDir;
            else if(app_dir && file_existsA(app_dir, filename, FALSE))
                curDir = app_dir;

            if(!file_existsA(systemDir, filename, FALSE))
                retval |= VFF_CURNEDEST;
        }
    }
    else /* not a shared file */
    {
        destDir = app_dir ? app_dir : "";
        if(filename)
        {
            GetWindowsDirectoryA( winDir, MAX_PATH );
            if(file_existsA(destDir, filename, FALSE)) curDir = destDir;
            else if(file_existsA(winDir, filename, FALSE))
                curDir = winDir;
            else if(file_existsA(systemDir, filename, FALSE))
                curDir = systemDir;

            if (app_dir && app_dir[0])
            {
                if(!file_existsA(app_dir, filename, FALSE))
                    retval |= VFF_CURNEDEST;
            }
            else if(file_existsA(NULL, filename, FALSE))
                retval |= VFF_CURNEDEST;
        }
    }

    /* Check to see if the file exists and is in use by another application */
    if (filename && file_existsA(curDir, filename, FALSE))
    {
        if (filename && !file_existsA(curDir, filename, TRUE))
           retval |= VFF_FILEINUSE;
    }

    if (dest_len && dest)
    {
        UINT len = strlen(destDir) + 1;
        if (*dest_len < len) retval |= VFF_BUFFTOOSMALL;
        lstrcpynA(dest, destDir, *dest_len);
        *dest_len = len;
    }
    if (curdir_len && cur_dir)
    {
        UINT len = strlen(curDir) + 1;
        if (*curdir_len < len) retval |= VFF_BUFFTOOSMALL;
        lstrcpynA(cur_dir, curDir, *curdir_len);
        *curdir_len = len;
    }

    TRACE("ret = %lu (%s%s%s) curdir=%s destdir=%s\n", retval,
          (retval & VFF_CURNEDEST) ? "VFF_CURNEDEST " : "",
          (retval & VFF_FILEINUSE) ? "VFF_FILEINUSE " : "",
          (retval & VFF_BUFFTOOSMALL) ? "VFF_BUFFTOOSMALL " : "",
          debugstr_a(cur_dir), debugstr_a(dest));

    return retval;
}

/*****************************************************************************
 * VerFindFileW (kernelbase.@)
 */
DWORD WINAPI VerFindFileW( DWORD flags, LPCWSTR filename, LPCWSTR win_dir, LPCWSTR app_dir,
                           LPWSTR cur_dir, PUINT curdir_len, LPWSTR dest, PUINT dest_len )
{
    DWORD retval = 0;
    const WCHAR *curDir;
    const WCHAR *destDir;

    TRACE("flags = %lx filename=%s windir=%s appdir=%s curdirlen=%p(%u) destdirlen=%p(%u)\n",
          flags, debugstr_w(filename), debugstr_w(win_dir), debugstr_w(app_dir),
          curdir_len, curdir_len ? *curdir_len : 0, dest_len, dest_len ? *dest_len : 0 );

    /* Figure out where the file should go; shared files default to the
       system directory */

    curDir = L"";

    if(flags & VFFF_ISSHAREDFILE)
    {
        destDir = system_dir;
        /* Were we given a filename?  If so, try to find the file. */
        if(filename)
        {
            if(file_existsW(destDir, filename, FALSE)) curDir = destDir;
            else if(app_dir && file_existsW(app_dir, filename, FALSE))
            {
                curDir = app_dir;
                retval |= VFF_CURNEDEST;
            }
        }
    }
    else /* not a shared file */
    {
        destDir = app_dir ? app_dir : L"";
        if(filename)
        {
            if(file_existsW(destDir, filename, FALSE)) curDir = destDir;
            else if(file_existsW(windows_dir, filename, FALSE))
            {
                curDir = windows_dir;
                retval |= VFF_CURNEDEST;
            }
            else if (file_existsW(system_dir, filename, FALSE))
            {
                curDir = system_dir;
                retval |= VFF_CURNEDEST;
            }
        }
    }

    if (filename && !file_existsW(curDir, filename, TRUE))
        retval |= VFF_FILEINUSE;

    if (dest_len && dest)
    {
        UINT len = lstrlenW(destDir) + 1;
        if (*dest_len < len) retval |= VFF_BUFFTOOSMALL;
        lstrcpynW(dest, destDir, *dest_len);
        *dest_len = len;
    }
    if (curdir_len && cur_dir)
    {
        UINT len = lstrlenW(curDir) + 1;
        if (*curdir_len < len) retval |= VFF_BUFFTOOSMALL;
        lstrcpynW(cur_dir, curDir, *curdir_len);
        *curdir_len = len;
    }

    TRACE("ret = %lu (%s%s%s) curdir=%s destdir=%s\n", retval,
          (retval & VFF_CURNEDEST) ? "VFF_CURNEDEST " : "",
          (retval & VFF_FILEINUSE) ? "VFF_FILEINUSE " : "",
          (retval & VFF_BUFFTOOSMALL) ? "VFF_BUFFTOOSMALL " : "",
          debugstr_w(cur_dir), debugstr_w(dest));
    return retval;
}


/***********************************************************************
 *         GetProductInfo   (kernelbase.@)
 */
BOOL WINAPI DECLSPEC_HOTPATCH GetProductInfo( DWORD os_major, DWORD os_minor,
                                              DWORD sp_major, DWORD sp_minor, DWORD *type )
{
    return RtlGetProductInfo( os_major, os_minor, sp_major, sp_minor, type );
}


/***********************************************************************
 *         GetVersion   (kernelbase.@)
 */
DWORD WINAPI GetVersion(void)
{
    OSVERSIONINFOEXW info;
    DWORD result;

    info.dwOSVersionInfoSize = sizeof(info);
    if (!GetVersionExW( (OSVERSIONINFOW *)&info )) return 0;

    result = MAKELONG( MAKEWORD( info.dwMajorVersion, info.dwMinorVersion ),
                       (info.dwPlatformId ^ 2) << 14 );

    if (info.dwPlatformId == VER_PLATFORM_WIN32_NT)
        result |= LOWORD(info.dwBuildNumber) << 16;
    return result;
}


/***********************************************************************
 *         GetVersionExA   (kernelbase.@)
 */
BOOL WINAPI GetVersionExA( OSVERSIONINFOA *info )
{
    OSVERSIONINFOEXW infoW;

    if (info->dwOSVersionInfoSize != sizeof(OSVERSIONINFOA) &&
        info->dwOSVersionInfoSize != sizeof(OSVERSIONINFOEXA))
    {
        WARN( "wrong OSVERSIONINFO size from app (got: %ld)\n", info->dwOSVersionInfoSize );
        SetLastError( ERROR_INSUFFICIENT_BUFFER );
        return FALSE;
    }

    infoW.dwOSVersionInfoSize = sizeof(infoW);
    if (!GetVersionExW( (OSVERSIONINFOW *)&infoW )) return FALSE;

    info->dwMajorVersion = infoW.dwMajorVersion;
    info->dwMinorVersion = infoW.dwMinorVersion;
    info->dwBuildNumber  = infoW.dwBuildNumber;
    info->dwPlatformId   = infoW.dwPlatformId;
    WideCharToMultiByte( CP_ACP, 0, infoW.szCSDVersion, -1,
                         info->szCSDVersion, sizeof(info->szCSDVersion), NULL, NULL );

    if (info->dwOSVersionInfoSize == sizeof(OSVERSIONINFOEXA))
    {
        OSVERSIONINFOEXA *vex = (OSVERSIONINFOEXA *)info;
        vex->wServicePackMajor = infoW.wServicePackMajor;
        vex->wServicePackMinor = infoW.wServicePackMinor;
        vex->wSuiteMask        = infoW.wSuiteMask;
        vex->wProductType      = infoW.wProductType;
    }
    return TRUE;
}


/***********************************************************************
 *         GetVersionExW   (kernelbase.@)
 */
BOOL WINAPI GetVersionExW( OSVERSIONINFOW *info )
{
    static INIT_ONCE init_once = INIT_ONCE_STATIC_INIT;

    if (info->dwOSVersionInfoSize != sizeof(OSVERSIONINFOW) &&
        info->dwOSVersionInfoSize != sizeof(OSVERSIONINFOEXW))
    {
        WARN( "wrong OSVERSIONINFO size from app (got: %ld)\n", info->dwOSVersionInfoSize );
        return FALSE;
    }

    if (!InitOnceExecuteOnce(&init_once, init_current_version, NULL, NULL)) return FALSE;

    info->dwMajorVersion = current_version.dwMajorVersion;
    info->dwMinorVersion = current_version.dwMinorVersion;
    info->dwBuildNumber  = current_version.dwBuildNumber;
    info->dwPlatformId   = current_version.dwPlatformId;
    wcscpy( info->szCSDVersion, current_version.szCSDVersion );

    if (info->dwOSVersionInfoSize == sizeof(OSVERSIONINFOEXW))
    {
        OSVERSIONINFOEXW *vex = (OSVERSIONINFOEXW *)info;
        vex->wServicePackMajor = current_version.wServicePackMajor;
        vex->wServicePackMinor = current_version.wServicePackMinor;
        vex->wSuiteMask        = current_version.wSuiteMask;
        vex->wProductType      = current_version.wProductType;
    }
    return TRUE;
}

static inline WCHAR ascii_tolower( WCHAR c )
{
    return (c >= 'A' && c <= 'Z') ? (c - 'A' + 'a') : c;
}

static BOOL ascii_eq_ci( const WCHAR *a, size_t len, const char *b )
{
    size_t i;

    for (i = 0; i < len; i++)
    {
        if (!b[i] || ascii_tolower( a[i] ) != (WCHAR)(unsigned char)b[i]) return FALSE;
    }
    return b[len] == 0;
}

static BOOL ascii_starts_with_ci( const WCHAR *a, size_t len, const char *prefix )
{
    size_t i;

    for (i = 0; prefix[i]; i++)
    {
        if (i >= len || ascii_tolower( a[i] ) != (WCHAR)(unsigned char)prefix[i]) return FALSE;
    }
    return TRUE;
}

static BOOL ascii_contains_ci( const WCHAR *a, size_t len, const char *sub )
{
    size_t sub_len = strlen( sub ), i;

    if (len < sub_len) return FALSE;
    for (i = 0; i <= len - sub_len; i++)
    {
        if (ascii_starts_with_ci( a + i, len - i, sub )) return TRUE;
    }
    return FALSE;
}

static BOOL is_valid_package_identifier( const WCHAR *str, size_t len, BOOL is_resource, UINT32 arch )
{
    static const char * const reserved_exact[] =
    {
        ".", "..", "con", "prn", "aux", "nul",
        "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9",
        "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9"
    };
    static const char * const reserved_prefix[] =
    {
        "con.", "prn.", "aux.", "nul.",
        "com1.", "com2.", "com3.", "com4.", "com5.", "com6.", "com7.", "com8.", "com9.",
        "lpt1.", "lpt2.", "lpt3.", "lpt4.", "lpt5.", "lpt6.", "lpt7.", "lpt8.", "lpt9.",
        "xn--"
    };
    size_t i;

    if (is_resource)
    {
        if (len == 0) return TRUE;
        if (len > PACKAGE_RESOURCEID_MAX_LENGTH) return FALSE;
        if (len == 1 && str[0] == '~')
            return arch == PROCESSOR_ARCHITECTURE_NEUTRAL;
    }
    else
    {
        if (len < PACKAGE_NAME_MIN_LENGTH || len > PACKAGE_NAME_MAX_LENGTH) return FALSE;
    }

    for (i = 0; i < len; i++)
    {
        WCHAR c = str[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '.' || c == '-'))
            return FALSE;
    }

    if (str[len - 1] == '.') return FALSE;

    for (i = 0; i < ARRAY_SIZE(reserved_exact); i++)
        if (ascii_eq_ci( str, len, reserved_exact[i] )) return FALSE;

    for (i = 0; i < ARRAY_SIZE(reserved_prefix); i++)
        if (ascii_starts_with_ci( str, len, reserved_prefix[i] )) return FALSE;

    if (ascii_contains_ci( str, len, ".xn--" )) return FALSE;

    return TRUE;
}

static BOOL is_valid_publisher_id( const WCHAR *str, size_t len )
{
    size_t i;

    if (len != PACKAGE_PUBLISHERID_MAX_LENGTH) return FALSE;
    for (i = 0; i < len; i++)
    {
        WCHAR c = ascii_tolower( str[i] );
        if (!((c >= '0' && c <= '9') ||
              (c >= 'a' && c <= 'z' && c != 'i' && c != 'l' && c != 'o' && c != 'u')))
            return FALSE;
    }
    return TRUE;
}

static BOOL is_valid_praid( const WCHAR *str, size_t len )
{
    size_t i;

    if (len < 1 || len >= PACKAGE_RELATIVE_APPLICATION_ID_MAX_LENGTH) return FALSE;
    for (i = 0; i < len; i++)
    {
        WCHAR c = str[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '.'))
            return FALSE;
    }
    return TRUE;
}

static inline UINT32 sha256_rotr( UINT32 x, unsigned int n )
{
    return (x >> n) | (x << (32 - n));
}

static void sha256_transform( UINT32 state[8], const BYTE block[64] )
{
    static const UINT32 k[64] =
    {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
    };
    UINT32 w[64], a, b, c, d, e, f, g, h;
    unsigned int i;

    for (i = 0; i < 16; i++)
    {
        w[i] = ((UINT32)block[i * 4] << 24) | ((UINT32)block[i * 4 + 1] << 16) |
               ((UINT32)block[i * 4 + 2] << 8) | (UINT32)block[i * 4 + 3];
    }
    for (i = 16; i < 64; i++)
    {
        UINT32 s0 = sha256_rotr( w[i - 15], 7 ) ^ sha256_rotr( w[i - 15], 18 ) ^ (w[i - 15] >> 3);
        UINT32 s1 = sha256_rotr( w[i - 2], 17 ) ^ sha256_rotr( w[i - 2], 19 ) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    a = state[0]; b = state[1]; c = state[2]; d = state[3];
    e = state[4]; f = state[5]; g = state[6]; h = state[7];

    for (i = 0; i < 64; i++)
    {
        UINT32 s1 = sha256_rotr( e, 6 ) ^ sha256_rotr( e, 11 ) ^ sha256_rotr( e, 25 );
        UINT32 ch = (e & f) ^ ((~e) & g);
        UINT32 t1 = h + s1 + ch + k[i] + w[i];
        UINT32 s0 = sha256_rotr( a, 2 ) ^ sha256_rotr( a, 13 ) ^ sha256_rotr( a, 22 );
        UINT32 maj = (a & b) ^ (a & c) ^ (b & c);
        UINT32 t2 = s0 + maj;

        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }

    state[0] += a; state[1] += b; state[2] += c; state[3] += d;
    state[4] += e; state[5] += f; state[6] += g; state[7] += h;
}

static void sha256_compute( const BYTE *data, size_t len, BYTE digest[32] )
{
    UINT32 state[8] =
    {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
    };
    BYTE tail[128];
    size_t pos = 0, rem, pad_len;
    UINT64 bit_len = (UINT64)len * 8;
    unsigned int i;

    while (len - pos >= 64)
    {
        sha256_transform( state, data + pos );
        pos += 64;
    }

    rem = len - pos;
    memset( tail, 0, sizeof(tail) );
    if (rem) memcpy( tail, data + pos, rem );
    tail[rem] = 0x80;
    pad_len = (rem < 56) ? 64 : 128;

    for (i = 0; i < 8; i++)
        tail[pad_len - 1 - i] = (BYTE)(bit_len >> (i * 8));

    sha256_transform( state, tail );
    if (pad_len == 128) sha256_transform( state, tail + 64 );

    for (i = 0; i < 8; i++)
    {
        digest[i * 4]     = (BYTE)(state[i] >> 24);
        digest[i * 4 + 1] = (BYTE)(state[i] >> 16);
        digest[i * 4 + 2] = (BYTE)(state[i] >> 8);
        digest[i * 4 + 3] = (BYTE)state[i];
    }
}

static BOOL derive_publisher_id( const WCHAR *publisher, WCHAR out[14] )
{
    static const char alpha[32] = "0123456789abcdefghjkmnpqrstvwxyz";
    BYTE h[32];
    size_t len;

    if (!publisher) return FALSE;
    len = wcslen( publisher );
    if (len < 3 || len > PACKAGE_PUBLISHER_MAX_LENGTH) return FALSE;

    sha256_compute( (const BYTE *)publisher, len * sizeof(WCHAR), h );

    out[0]  = alpha[h[0] >> 3];
    out[1]  = alpha[((h[0] & 0x07) << 2) | (h[1] >> 6)];
    out[2]  = alpha[(h[1] >> 1) & 0x1F];
    out[3]  = alpha[((h[1] & 0x01) << 4) | (h[2] >> 4)];
    out[4]  = alpha[((h[2] & 0x0F) << 1) | (h[3] >> 7)];
    out[5]  = alpha[(h[3] >> 2) & 0x1F];
    out[6]  = alpha[((h[3] & 0x03) << 3) | (h[4] >> 5)];
    out[7]  = alpha[h[4] & 0x1F];
    out[8]  = alpha[h[5] >> 3];
    out[9]  = alpha[((h[5] & 0x07) << 2) | (h[6] >> 6)];
    out[10] = alpha[(h[6] >> 1) & 0x1F];
    out[11] = alpha[((h[6] & 0x01) << 4) | (h[7] >> 4)];
    out[12] = alpha[(h[7] & 0x0F) << 1];
    out[13] = 0;
    return TRUE;
}

static BOOL get_package_id_publisher_id( const PACKAGE_ID *id, WCHAR out[14] )
{
    if (id->publisherId)
    {
        size_t len = wcslen( id->publisherId );
        if (!is_valid_publisher_id( id->publisherId, len )) return FALSE;
        memcpy( out, id->publisherId, 14 * sizeof(WCHAR) );
        return TRUE;
    }
    return derive_publisher_id( id->publisher, out );
}

static const struct
{
    UINT32 code;
    const WCHAR *name;
}
arch_names[] =
{
    {PROCESSOR_ARCHITECTURE_INTEL,         L"x86"},
    {PROCESSOR_ARCHITECTURE_ARM,           L"arm"},
    {PROCESSOR_ARCHITECTURE_AMD64,         L"x64"},
    {PROCESSOR_ARCHITECTURE_NEUTRAL,       L"neutral"},
    {PROCESSOR_ARCHITECTURE_ARM64,         L"arm64"},
    {PROCESSOR_ARCHITECTURE_IA32_ON_ARM64, L"x86a64"},
    {PROCESSOR_ARCHITECTURE_UNKNOWN,       L"unknown"},
};

static UINT32 processor_arch_from_string( const WCHAR *str, size_t len )
{
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(arch_names); ++i)
    {
        size_t alen = wcslen( arch_names[i].name );
        if (alen == len)
        {
            size_t j;
            for (j = 0; j < len; j++)
                if (ascii_tolower( str[j] ) != arch_names[i].name[j]) break;
            if (j == len) return arch_names[i].code;
        }
    }
    return ~0u;
}

static const WCHAR *processor_arch_from_code( UINT32 code )
{
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(arch_names); ++i)
        if (arch_names[i].code == code)
            return arch_names[i].name;

    return NULL;
}

static BOOL parse_package_version( const WCHAR *str, size_t len, PACKAGE_VERSION *ver )
{
    USHORT parts[4];
    size_t pos = 0;
    int part;

    if (len < PACKAGE_VERSION_MIN_LENGTH || len > PACKAGE_VERSION_MAX_LENGTH) return FALSE;

    for (part = 0; part < 4; part++)
    {
        UINT32 val = 0;
        int digits = 0;

        while (pos < len && str[pos] >= '0' && str[pos] <= '9')
        {
            if (++digits > 5) return FALSE;
            val = val * 10 + (str[pos] - '0');
            if (val > 65535) return FALSE;
            pos++;
        }
        if (digits == 0) return FALSE;
        parts[part] = (USHORT)val;

        if (part < 3)
        {
            if (pos >= len || str[pos] != '.') return FALSE;
            pos++;
        }
    }
    if (pos != len) return FALSE;

    ver->Major    = parts[0];
    ver->Minor    = parts[1];
    ver->Build    = parts[2];
    ver->Revision = parts[3];
    return TRUE;
}

struct parsed_package_full_name
{
    const WCHAR *name;
    size_t       name_len;
    PACKAGE_VERSION version;
    UINT32       arch;
    const WCHAR *resource_id;
    size_t       resource_len;
    const WCHAR *publisher_id;
};

static BOOL parse_package_full_name( const WCHAR *full_name, struct parsed_package_full_name *out )
{
    const WCHAR *p1, *p2, *p3, *p4, *pub;
    size_t name_len, ver_len, arch_len, res_len, pub_len;
    UINT32 arch;

    if (!full_name) return FALSE;

    if (!(p1 = wcschr( full_name, '_' ))) return FALSE;
    if (!(p2 = wcschr( p1 + 1, '_' ))) return FALSE;
    if (!(p3 = wcschr( p2 + 1, '_' ))) return FALSE;
    if (!(p4 = wcschr( p3 + 1, '_' ))) return FALSE;

    name_len = p1 - full_name;
    ver_len  = p2 - (p1 + 1);
    arch_len = p3 - (p2 + 1);
    res_len  = p4 - (p3 + 1);
    pub      = p4 + 1;
    pub_len  = wcslen( pub );

    if (!is_valid_package_identifier( full_name, name_len, FALSE, 0 )) return FALSE;
    if (!parse_package_version( p1 + 1, ver_len, &out->version )) return FALSE;
    if ((arch = processor_arch_from_string( p2 + 1, arch_len )) == ~0u) return FALSE;
    if (!is_valid_package_identifier( p3 + 1, res_len, TRUE, arch )) return FALSE;
    if (!is_valid_publisher_id( pub, pub_len )) return FALSE;

    out->name         = full_name;
    out->name_len     = name_len;
    out->arch         = arch;
    out->resource_id  = p3 + 1;
    out->resource_len = res_len;
    out->publisher_id = pub;
    return TRUE;
}

static BOOL parse_package_family_name( const WCHAR *family_name, const WCHAR **name_out,
                                       size_t *name_len_out, const WCHAR **pub_out )
{
    const WCHAR *sep, *pub;
    size_t name_len, pub_len;

    if (!family_name) return FALSE;
    if (!(sep = wcschr( family_name, '_' ))) return FALSE;

    name_len = sep - family_name;
    pub      = sep + 1;
    pub_len  = wcslen( pub );

    if (!is_valid_package_identifier( family_name, name_len, FALSE, 0 )) return FALSE;
    if (!is_valid_publisher_id( pub, pub_len )) return FALSE;

    if (name_out) *name_out = family_name;
    if (name_len_out) *name_len_out = name_len;
    if (pub_out) *pub_out = pub;
    return TRUE;
}

static LONG validate_process_handle_for_appmodel( HANDLE process )
{
    HANDLE token;

    if (!process) return ERROR_INVALID_PARAMETER;
    if (process == GetCurrentProcess()) return ERROR_SUCCESS;
    if (!OpenProcessToken( process, TOKEN_QUERY, &token ))
        return GetLastError();
    CloseHandle( token );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         GetCurrentApplicationUserModelId   (kernelbase.@)
 */
LONG WINAPI /* DECLSPEC_HOTPATCH */ GetCurrentApplicationUserModelId( UINT32 *length, WCHAR *id )
{
    TRACE( "(%p %p)\n", length, id );
    if (!length || (*length && !id)) return ERROR_INVALID_PARAMETER;
    return APPMODEL_ERROR_NO_APPLICATION;
}

/***********************************************************************
 *         GetCurrentPackageFamilyName   (kernelbase.@)
 */
LONG WINAPI /* DECLSPEC_HOTPATCH */ GetCurrentPackageFamilyName( UINT32 *length, WCHAR *name )
{
    TRACE( "(%p %p)\n", length, name );
    if (!length || (*length && !name)) return ERROR_INVALID_PARAMETER;
    return APPMODEL_ERROR_NO_PACKAGE;
}

/***********************************************************************
 *         GetCurrentPackageFullName   (kernelbase.@)
 */
LONG WINAPI /* DECLSPEC_HOTPATCH */ GetCurrentPackageFullName( UINT32 *length, WCHAR *name )
{
    TRACE( "(%p %p)\n", length, name );
    if (!length || (*length && !name)) return ERROR_INVALID_PARAMETER;
    return APPMODEL_ERROR_NO_PACKAGE;
}

/***********************************************************************
 *         GetCurrentPackageId   (kernelbase.@)
 */
LONG WINAPI /* DECLSPEC_HOTPATCH */ GetCurrentPackageId( UINT32 *len, BYTE *buffer )
{
    TRACE( "(%p %p)\n", len, buffer );
    if (!len || (*len && !buffer)) return ERROR_INVALID_PARAMETER;
    return APPMODEL_ERROR_NO_PACKAGE;
}

/***********************************************************************
 *         GetCurrentPackageInfo   (kernelbase.@)
 */
LONG WINAPI GetCurrentPackageInfo( const UINT32 flags, UINT32 *buffer_size, BYTE *buffer, UINT32 *count )
{
    TRACE( "(%#x %p %p %p)\n", flags, buffer_size, buffer, count );
    if (!buffer_size || (*buffer_size && !buffer) || (buffer && !count))
        return ERROR_INVALID_PARAMETER;
    return APPMODEL_ERROR_NO_PACKAGE;
}

/***********************************************************************
 *         GetCurrentPackagePath   (kernelbase.@)
 */
LONG WINAPI /* DECLSPEC_HOTPATCH */ GetCurrentPackagePath( UINT32 *length, WCHAR *path )
{
    TRACE( "(%p %p)\n", length, path );
    if (!length || (*length && !path)) return ERROR_INVALID_PARAMETER;
    return APPMODEL_ERROR_NO_PACKAGE;
}

/***********************************************************************
 *         GetApplicationUserModelId   (kernelbase.@)
 */
LONG WINAPI GetApplicationUserModelId( HANDLE process, UINT32 *length, WCHAR *id )
{
    LONG ret;

    TRACE( "(%p %p %p)\n", process, length, id );
    if (!process || !length || (*length && !id)) return ERROR_INVALID_PARAMETER;
    if ((ret = validate_process_handle_for_appmodel( process ))) return ret;
    return APPMODEL_ERROR_NO_APPLICATION;
}

/***********************************************************************
 *         GetPackageFullName   (kernelbase.@)
 */
LONG WINAPI /* DECLSPEC_HOTPATCH */ GetPackageFullName( HANDLE process, UINT32 *length, WCHAR *name )
{
    LONG ret;

    TRACE( "(%p %p %p)\n", process, length, name );
    if (!process || !length || (*length && !name)) return ERROR_INVALID_PARAMETER;
    if ((ret = validate_process_handle_for_appmodel( process ))) return ret;
    return APPMODEL_ERROR_NO_PACKAGE;
}

/***********************************************************************
 *         GetPackageFamilyName   (kernelbase.@)
 */
LONG WINAPI /* DECLSPEC_HOTPATCH */ GetPackageFamilyName( HANDLE process, UINT32 *length, WCHAR *name )
{
    LONG ret;

    TRACE( "(%p %p %p)\n", process, length, name );
    if (!process || !length || (*length && !name)) return ERROR_INVALID_PARAMETER;
    if ((ret = validate_process_handle_for_appmodel( process ))) return ret;
    return APPMODEL_ERROR_NO_PACKAGE;
}

/***********************************************************************
 *         GetPackageId   (kernelbase.@)
 */
LONG WINAPI GetPackageId( HANDLE process, UINT32 *length, BYTE *buffer )
{
    LONG ret;

    TRACE( "(%p %p %p)\n", process, length, buffer );
    if (!process || !length || (*length && !buffer)) return ERROR_INVALID_PARAMETER;
    if ((ret = validate_process_handle_for_appmodel( process ))) return ret;
    return APPMODEL_ERROR_NO_PACKAGE;
}

/***********************************************************************
 *         GetPackagePath   (kernelbase.@)
 */
LONG WINAPI GetPackagePath( const PACKAGE_ID *id, UINT32 reserved, UINT32 *length, WCHAR *path )
{
    UINT32 req = 0;
    LONG ret;

    TRACE( "(%p %#x %p %p)\n", id, reserved, length, path );
    if (!id || !length || (*length && !path)) return ERROR_INVALID_PARAMETER;

    ret = PackageFullNameFromId( id, &req, NULL );
    if (ret != ERROR_INSUFFICIENT_BUFFER && ret != ERROR_SUCCESS)
        return ERROR_INVALID_PARAMETER;

    return ERROR_NOT_FOUND;
}

/***********************************************************************
 *         GetPackagePathByFullName   (kernelbase.@)
 */
LONG WINAPI GetPackagePathByFullName( const WCHAR *name, UINT32 *len, WCHAR *path )
{
    struct parsed_package_full_name parsed;

    TRACE( "(%s %p %p)\n", debugstr_w(name), len, path );
    if (!name || !len || (*len && !path)) return ERROR_INVALID_PARAMETER;
    if (!parse_package_full_name( name, &parsed )) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

/***********************************************************************
 *         OpenPackageInfoByFullName   (kernelbase.@)
 */
LONG WINAPI OpenPackageInfoByFullName( const WCHAR *full_name, UINT32 reserved, PACKAGE_INFO_REFERENCE *ref )
{
    struct parsed_package_full_name parsed;

    TRACE( "(%s %#x %p)\n", debugstr_w(full_name), reserved, ref );
    if (!full_name || !ref || reserved) return ERROR_INVALID_PARAMETER;
    if (!parse_package_full_name( full_name, &parsed )) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

/***********************************************************************
 *         GetPackageInfo   (kernelbase.@)
 */
LONG WINAPI GetPackageInfo( PACKAGE_INFO_REFERENCE ref, UINT32 flags, UINT32 *buffer_length,
                            BYTE *buffer, UINT32 *count )
{
    TRACE( "(%p %#x %p %p %p)\n", ref, flags, buffer_length, buffer, count );
    if (!ref || !buffer_length || (*buffer_length && !buffer) || (buffer && !count))
        return ERROR_INVALID_PARAMETER;
    return ERROR_INVALID_PARAMETER;
}

/***********************************************************************
 *         ClosePackageInfo   (kernelbase.@)
 */
LONG WINAPI ClosePackageInfo( PACKAGE_INFO_REFERENCE ref )
{
    TRACE( "(%p)\n", ref );
    if (!ref) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         GetPackagesByPackageFamily   (kernelbase.@)
 */
LONG WINAPI DECLSPEC_HOTPATCH GetPackagesByPackageFamily(const WCHAR *family_name, UINT32 *count,
                                                         WCHAR *full_names, UINT32 *buffer_len, WCHAR *buffer)
{
    FIXME( "(%s %p %p %p %p): stub\n", debugstr_w(family_name), count, full_names, buffer_len, buffer );

    if (!count || !buffer_len)
        return ERROR_INVALID_PARAMETER;

    *count = 0;
    *buffer_len = 0;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         PackageIdFromFullName   (kernelbase.@)
 */
LONG WINAPI PackageIdFromFullName( const WCHAR *full_name, UINT32 flags, UINT32 *buffer_length, BYTE *buffer )
{
    struct parsed_package_full_name parsed;
    PACKAGE_ID *id = (PACKAGE_ID *)buffer;
    UINT32 size, buffer_size;

    TRACE( "full_name %s, flags %#x, buffer_length %p, buffer %p.\n",
           debugstr_w(full_name), flags, buffer_length, buffer );

    if (!full_name || !buffer_length || (*buffer_length && !buffer))
        return ERROR_INVALID_PARAMETER;

    if (!parse_package_full_name( full_name, &parsed ))
        return ERROR_INVALID_PARAMETER;

    if (flags & PACKAGE_INFORMATION_FULL)
        return ERROR_NOT_FOUND;

    if (flags)
        FIXME( "Flags %#x are not supported.\n", flags );

    size = sizeof(*id) + (UINT32)((parsed.name_len + 1 + parsed.resource_len + 1 +
                                   PACKAGE_PUBLISHERID_MAX_LENGTH + 1) * sizeof(WCHAR));
    buffer_size = *buffer_length;
    *buffer_length = size;
    if (buffer_size < size)
        return ERROR_INSUFFICIENT_BUFFER;

    memset( id, 0, sizeof(*id) );
    id->processorArchitecture = parsed.arch;
    id->version = parsed.version;
    buffer += sizeof(*id);

    id->name = (WCHAR *)buffer;
    memcpy( id->name, parsed.name, parsed.name_len * sizeof(WCHAR) );
    id->name[parsed.name_len] = 0;
    buffer += (parsed.name_len + 1) * sizeof(WCHAR);

    id->resourceId = (WCHAR *)buffer;
    if (parsed.resource_len)
        memcpy( id->resourceId, parsed.resource_id, parsed.resource_len * sizeof(WCHAR) );
    id->resourceId[parsed.resource_len] = 0;
    buffer += (parsed.resource_len + 1) * sizeof(WCHAR);

    id->publisherId = (WCHAR *)buffer;
    memcpy( id->publisherId, parsed.publisher_id, (PACKAGE_PUBLISHERID_MAX_LENGTH + 1) * sizeof(WCHAR) );

    return ERROR_SUCCESS;
}

/***********************************************************************
 *         PackageFullNameFromId   (kernelbase.@)
 */
LONG WINAPI PackageFullNameFromId( const PACKAGE_ID *id, UINT32 *length, WCHAR *buffer )
{
    WCHAR full_name[PACKAGE_FULL_NAME_MAX_LENGTH + 1];
    WCHAR pub_id[14];
    const WCHAR *arch, *res;
    size_t name_len, res_len;
    UINT32 req;
    int written;

    TRACE( "id %p, length %p, buffer %p\n", id, length, buffer );

    if (!id || !length || (*length && !buffer))
        return ERROR_INVALID_PARAMETER;

    if (!id->name)
        return ERROR_INVALID_PARAMETER;
    name_len = wcslen( id->name );
    if (!is_valid_package_identifier( id->name, name_len, FALSE, 0 ))
        return ERROR_INVALID_PARAMETER;

    if (!(arch = processor_arch_from_code( id->processorArchitecture )))
        return ERROR_INVALID_PARAMETER;

    res = id->resourceId ? id->resourceId : L"";
    res_len = wcslen( res );
    if (!is_valid_package_identifier( res, res_len, TRUE, id->processorArchitecture ))
        return ERROR_INVALID_PARAMETER;

    if (!get_package_id_publisher_id( id, pub_id ))
        return ERROR_INVALID_PARAMETER;

    written = swprintf( full_name, ARRAY_SIZE(full_name), L"%s_%u.%u.%u.%u_%s_%s_%s",
                        id->name, id->version.Major, id->version.Minor,
                        id->version.Build, id->version.Revision, arch, res, pub_id );
    if (written < 0)
        return ERROR_INVALID_PARAMETER;

    req = (UINT32)written + 1;
    if (*length < req)
    {
        *length = req;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memcpy( buffer, full_name, req * sizeof(WCHAR) );
    *length = req;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         PackageFamilyNameFromId   (kernelbase.@)
 */
LONG WINAPI PackageFamilyNameFromId( const PACKAGE_ID *id, UINT32 *length, WCHAR *buffer )
{
    WCHAR pub_id[14];
    size_t name_len;
    UINT32 req;

    TRACE( "id %p, length %p, buffer %p\n", id, length, buffer );

    if (!id || !length || (*length && !buffer))
        return ERROR_INVALID_PARAMETER;

    if (!id->name)
        return ERROR_INVALID_PARAMETER;
    name_len = wcslen( id->name );
    if (!is_valid_package_identifier( id->name, name_len, FALSE, 0 ))
        return ERROR_INVALID_PARAMETER;

    if (!get_package_id_publisher_id( id, pub_id ))
        return ERROR_INVALID_PARAMETER;

    req = (UINT32)name_len + 1 + PACKAGE_PUBLISHERID_MAX_LENGTH + 1;
    if (*length < req)
    {
        *length = req;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memcpy( buffer, id->name, name_len * sizeof(WCHAR) );
    buffer[name_len] = '_';
    memcpy( buffer + name_len + 1, pub_id, (PACKAGE_PUBLISHERID_MAX_LENGTH + 1) * sizeof(WCHAR) );
    *length = req;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         PackageFamilyNameFromFullName   (kernelbase.@)
 */
LONG WINAPI PackageFamilyNameFromFullName( const WCHAR *full_name, UINT32 *length, WCHAR *buffer )
{
    struct parsed_package_full_name parsed;
    UINT32 req;

    TRACE( "full_name %s, length %p, buffer %p\n", debugstr_w(full_name), length, buffer );

    if (!full_name || !length || (*length && !buffer))
        return ERROR_INVALID_PARAMETER;

    if (!parse_package_full_name( full_name, &parsed ))
        return ERROR_INVALID_PARAMETER;

    req = (UINT32)parsed.name_len + 1 + PACKAGE_PUBLISHERID_MAX_LENGTH + 1;
    if (*length < req)
    {
        *length = req;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memcpy( buffer, parsed.name, parsed.name_len * sizeof(WCHAR) );
    buffer[parsed.name_len] = '_';
    memcpy( buffer + parsed.name_len + 1, parsed.publisher_id,
            (PACKAGE_PUBLISHERID_MAX_LENGTH + 1) * sizeof(WCHAR) );
    *length = req;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         PackageNameAndPublisherIdFromFamilyName   (kernelbase.@)
 */
LONG WINAPI PackageNameAndPublisherIdFromFamilyName( const WCHAR *family_name, UINT32 *name_length,
                                                     WCHAR *name, UINT32 *pub_length, WCHAR *pub_id )
{
    const WCHAR *parsed_name, *parsed_pub;
    size_t parsed_name_len;
    UINT32 req_name, req_pub;

    TRACE( "family_name %s, name_length %p, name %p, pub_length %p, pub_id %p\n",
           debugstr_w(family_name), name_length, name, pub_length, pub_id );

    if (!family_name || !name_length || (*name_length && !name) ||
        !pub_length || (*pub_length && !pub_id))
        return ERROR_INVALID_PARAMETER;

    if (!parse_package_family_name( family_name, &parsed_name, &parsed_name_len, &parsed_pub ))
        return ERROR_INVALID_PARAMETER;

    req_name = (UINT32)parsed_name_len + 1;
    req_pub  = PACKAGE_PUBLISHERID_MAX_LENGTH + 1;

    if (*name_length < req_name || *pub_length < req_pub)
    {
        *name_length = req_name;
        *pub_length  = req_pub;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memcpy( name, parsed_name, parsed_name_len * sizeof(WCHAR) );
    name[parsed_name_len] = 0;
    memcpy( pub_id, parsed_pub, req_pub * sizeof(WCHAR) );
    *name_length = req_name;
    *pub_length  = req_pub;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         FormatApplicationUserModelId   (kernelbase.@)
 */
LONG WINAPI FormatApplicationUserModelId( const WCHAR *family_name, const WCHAR *praid,
                                          UINT32 *length, WCHAR *aumid )
{
    size_t pfn_len, praid_len;
    UINT32 req;

    TRACE( "family_name %s, praid %s, length %p, aumid %p\n",
           debugstr_w(family_name), debugstr_w(praid), length, aumid );

    if (!family_name || !praid || !length || (*length && !aumid))
        return ERROR_INVALID_PARAMETER;

    if (!parse_package_family_name( family_name, NULL, NULL, NULL ))
        return ERROR_INVALID_PARAMETER;

    praid_len = wcslen( praid );
    if (!is_valid_praid( praid, praid_len ))
        return ERROR_INVALID_PARAMETER;

    pfn_len = wcslen( family_name );
    req = (UINT32)(pfn_len + 1 + praid_len + 1);
    if (*length < req)
    {
        *length = req;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memcpy( aumid, family_name, pfn_len * sizeof(WCHAR) );
    aumid[pfn_len] = '!';
    memcpy( aumid + pfn_len + 1, praid, (praid_len + 1) * sizeof(WCHAR) );
    *length = req;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         ParseApplicationUserModelId   (kernelbase.@)
 */
LONG WINAPI ParseApplicationUserModelId( const WCHAR *aumid, UINT32 *pfn_length, WCHAR *pfn,
                                         UINT32 *praid_length, WCHAR *praid )
{
    const WCHAR *bang, *praid_str;
    WCHAR pfn_tmp[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    size_t pfn_len, praid_len;
    UINT32 req_pfn, req_praid;

    TRACE( "aumid %s, pfn_length %p, pfn %p, praid_length %p, praid %p\n",
           debugstr_w(aumid), pfn_length, pfn, praid_length, praid );

    if (!aumid || !pfn_length || (*pfn_length && !pfn) ||
        !praid_length || (*praid_length && !praid))
        return ERROR_INVALID_PARAMETER;

    if (!(bang = wcschr( aumid, '!' )))
        return ERROR_INVALID_PARAMETER;

    pfn_len = bang - aumid;
    if (pfn_len < PACKAGE_FAMILY_NAME_MIN_LENGTH || pfn_len > PACKAGE_FAMILY_NAME_MAX_LENGTH)
        return ERROR_INVALID_PARAMETER;

    memcpy( pfn_tmp, aumid, pfn_len * sizeof(WCHAR) );
    pfn_tmp[pfn_len] = 0;
    if (!parse_package_family_name( pfn_tmp, NULL, NULL, NULL ))
        return ERROR_INVALID_PARAMETER;

    praid_str = bang + 1;
    praid_len = wcslen( praid_str );
    if (!is_valid_praid( praid_str, praid_len ))
        return ERROR_INVALID_PARAMETER;

    req_pfn   = (UINT32)pfn_len + 1;
    req_praid = (UINT32)praid_len + 1;

    if (*pfn_length < req_pfn || *praid_length < req_praid)
    {
        *pfn_length   = req_pfn;
        *praid_length = req_praid;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memcpy( pfn, pfn_tmp, req_pfn * sizeof(WCHAR) );
    memcpy( praid, praid_str, req_praid * sizeof(WCHAR) );
    *pfn_length   = req_pfn;
    *praid_length = req_praid;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *         VerifyApplicationUserModelId   (kernelbase.@)
 */
LONG WINAPI VerifyApplicationUserModelId( const WCHAR *aumid )
{
    UINT32 pfn_len = 0, praid_len = 0;
    LONG ret;

    TRACE( "(%s)\n", debugstr_w(aumid) );
    if (!aumid) return ERROR_INVALID_PARAMETER;
    ret = ParseApplicationUserModelId( aumid, &pfn_len, NULL, &praid_len, NULL );
    return (ret == ERROR_INSUFFICIENT_BUFFER) ? ERROR_SUCCESS : ret;
}

/***********************************************************************
 *         VerifyPackageFamilyName   (kernelbase.@)
 */
LONG WINAPI VerifyPackageFamilyName( const WCHAR *family_name )
{
    TRACE( "(%s)\n", debugstr_w(family_name) );
    if (!family_name) return ERROR_INVALID_PARAMETER;
    return parse_package_family_name( family_name, NULL, NULL, NULL ) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

/***********************************************************************
 *         VerifyPackageFullName   (kernelbase.@)
 */
LONG WINAPI VerifyPackageFullName( const WCHAR *full_name )
{
    struct parsed_package_full_name parsed;

    TRACE( "(%s)\n", debugstr_w(full_name) );
    if (!full_name) return ERROR_INVALID_PARAMETER;
    return parse_package_full_name( full_name, &parsed ) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

/***********************************************************************
 *         VerifyPackageId   (kernelbase.@)
 */
LONG WINAPI VerifyPackageId( const PACKAGE_ID *id )
{
    UINT32 len = 0;
    LONG ret;

    TRACE( "(%p)\n", id );
    if (!id) return ERROR_INVALID_PARAMETER;
    ret = PackageFullNameFromId( id, &len, NULL );
    return (ret == ERROR_INSUFFICIENT_BUFFER) ? ERROR_SUCCESS : ret;
}
