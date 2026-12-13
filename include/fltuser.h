/*
 * Copyright (C) 2026 Alistair Leslie-Hughes
 * Copyright (C) 2026 Wine contributors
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
#ifndef __FLTUSER_H__
#define __FLTUSER_H__

#ifndef WINE_NTSTATUS_DECLARED
#define WINE_NTSTATUS_DECLARED
typedef LONG NTSTATUS;
#endif

#include <fltuserstructures.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef HANDLE HFILTER;
typedef HANDLE HFILTER_INSTANCE;

#define FLT_PORT_FLAG_SYNC_HANDLE 0x00000001

#define FLTFL_AGGREGATE_INFO_IS_MINIFILTER   0x00000001
#define FLTFL_AGGREGATE_INFO_IS_LEGACYFILTER 0x00000002

#define FLTFL_ASI_IS_MINIFILTER   0x00000001
#define FLTFL_ASI_IS_LEGACYFILTER 0x00000002

#define FLTFL_VSI_DETACHED_VOLUME 0x00000001

#define FLTFL_IASI_IS_MINIFILTER   0x00000001
#define FLTFL_IASI_IS_LEGACYFILTER 0x00000002

typedef enum _FILTER_INFORMATION_CLASS
{
    FilterFullInformation              = 0,
    FilterAggregateBasicInformation    = 1,
    FilterAggregateStandardInformation = 2
} FILTER_INFORMATION_CLASS, *PFILTER_INFORMATION_CLASS;

typedef enum _INSTANCE_INFORMATION_CLASS
{
    InstanceBasicInformation             = 0,
    InstancePartialInformation           = 1,
    InstanceFullInformation              = 2,
    InstanceAggregateStandardInformation = 3
} INSTANCE_INFORMATION_CLASS, *PINSTANCE_INFORMATION_CLASS;

typedef enum _FILTER_VOLUME_INFORMATION_CLASS
{
    FilterVolumeBasicInformation    = 0,
    FilterVolumeStandardInformation = 1
} FILTER_VOLUME_INFORMATION_CLASS, *PFILTER_VOLUME_INFORMATION_CLASS;

typedef struct _FILTER_FULL_INFORMATION
{
    ULONG  NextEntryOffset;
    ULONG  FrameID;
    ULONG  NumberOfInstances;
    USHORT FilterNameLength;
    WCHAR  FilterNameBuffer[1];
} FILTER_FULL_INFORMATION, *PFILTER_FULL_INFORMATION;

typedef struct _FILTER_AGGREGATE_BASIC_INFORMATION
{
    ULONG NextEntryOffset;
    ULONG Flags;
    union
    {
        struct
        {
            ULONG  FrameID;
            ULONG  NumberOfInstances;
            USHORT FilterNameLength;
            USHORT FilterNameBufferOffset;
            USHORT FilterAltitudeLength;
            USHORT FilterAltitudeBufferOffset;
        } MiniFilter;
        struct
        {
            USHORT FilterNameLength;
            USHORT FilterNameBufferOffset;
        } LegacyFilter;
    } Type;
} FILTER_AGGREGATE_BASIC_INFORMATION, *PFILTER_AGGREGATE_BASIC_INFORMATION;

typedef struct _FILTER_AGGREGATE_STANDARD_INFORMATION
{
    ULONG NextEntryOffset;
    ULONG Flags;
    union
    {
        struct
        {
            ULONG  Flags;
            ULONG  FrameID;
            ULONG  NumberOfInstances;
            USHORT FilterNameLength;
            USHORT FilterNameBufferOffset;
            USHORT FilterAltitudeLength;
            USHORT FilterAltitudeBufferOffset;
        } MiniFilter;
        struct
        {
            ULONG  Flags;
            USHORT FilterNameLength;
            USHORT FilterNameBufferOffset;
            USHORT FilterAltitudeLength;
            USHORT FilterAltitudeBufferOffset;
        } LegacyFilter;
    } Type;
} FILTER_AGGREGATE_STANDARD_INFORMATION, *PFILTER_AGGREGATE_STANDARD_INFORMATION;

typedef struct _INSTANCE_BASIC_INFORMATION
{
    ULONG  NextEntryOffset;
    USHORT InstanceNameLength;
    USHORT InstanceNameBufferOffset;
} INSTANCE_BASIC_INFORMATION, *PINSTANCE_BASIC_INFORMATION;

typedef struct _INSTANCE_PARTIAL_INFORMATION
{
    ULONG  NextEntryOffset;
    USHORT InstanceNameLength;
    USHORT InstanceNameBufferOffset;
    USHORT AltitudeLength;
    USHORT AltitudeBufferOffset;
} INSTANCE_PARTIAL_INFORMATION, *PINSTANCE_PARTIAL_INFORMATION;

typedef struct _INSTANCE_FULL_INFORMATION
{
    ULONG  NextEntryOffset;
    USHORT InstanceNameLength;
    USHORT InstanceNameBufferOffset;
    USHORT AltitudeLength;
    USHORT AltitudeBufferOffset;
    USHORT VolumeNameLength;
    USHORT VolumeNameBufferOffset;
    USHORT FilterNameLength;
    USHORT FilterNameBufferOffset;
} INSTANCE_FULL_INFORMATION, *PINSTANCE_FULL_INFORMATION;

typedef struct _INSTANCE_AGGREGATE_STANDARD_INFORMATION
{
    ULONG NextEntryOffset;
    ULONG Flags;
    union
    {
        struct
        {
            ULONG  Flags;
            ULONG  FrameID;
            FLT_FILESYSTEM_TYPE VolumeFileSystemType;
            USHORT InstanceNameLength;
            USHORT InstanceNameBufferOffset;
            USHORT AltitudeLength;
            USHORT AltitudeBufferOffset;
            USHORT VolumeNameLength;
            USHORT VolumeNameBufferOffset;
            USHORT FilterNameLength;
            USHORT FilterNameBufferOffset;
            ULONG  SupportedFeatures;
        } MiniFilter;
        struct
        {
            ULONG  Flags;
            USHORT AltitudeLength;
            USHORT AltitudeBufferOffset;
            USHORT VolumeNameLength;
            USHORT VolumeNameBufferOffset;
            USHORT FilterNameLength;
            USHORT FilterNameBufferOffset;
            ULONG  SupportedFeatures;
        } LegacyFilter;
    } Type;
} INSTANCE_AGGREGATE_STANDARD_INFORMATION, *PINSTANCE_AGGREGATE_STANDARD_INFORMATION;

typedef struct _FILTER_VOLUME_BASIC_INFORMATION
{
    USHORT FilterVolumeNameLength;
    WCHAR  FilterVolumeName[1];
} FILTER_VOLUME_BASIC_INFORMATION, *PFILTER_VOLUME_BASIC_INFORMATION;

typedef struct _FILTER_VOLUME_STANDARD_INFORMATION
{
    ULONG               NextEntryOffset;
    ULONG               Flags;
    ULONG               FrameID;
    FLT_FILESYSTEM_TYPE FileSystemType;
    USHORT              FilterVolumeNameLength;
    WCHAR               FilterVolumeName[1];
} FILTER_VOLUME_STANDARD_INFORMATION, *PFILTER_VOLUME_STANDARD_INFORMATION;

struct _OVERLAPPED;

HRESULT WINAPI FilterAttach(LPCWSTR, LPCWSTR, LPCWSTR, DWORD, LPWSTR);
HRESULT WINAPI FilterAttachAtAltitude(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, DWORD, LPWSTR);
HRESULT WINAPI FilterClose(HFILTER);
HRESULT WINAPI FilterConnectCommunicationPort(LPCWSTR, DWORD, LPCVOID, WORD, LPSECURITY_ATTRIBUTES, HANDLE *);
HRESULT WINAPI FilterCreate(LPCWSTR, HFILTER *);
HRESULT WINAPI FilterDetach(LPCWSTR, LPCWSTR, LPCWSTR);
HRESULT WINAPI FilterFindClose(HANDLE);
HRESULT WINAPI FilterFindFirst(FILTER_INFORMATION_CLASS, LPVOID, DWORD, LPDWORD, LPHANDLE);
HRESULT WINAPI FilterFindNext(HANDLE, FILTER_INFORMATION_CLASS, LPVOID, DWORD, LPDWORD);
HRESULT WINAPI FilterGetDosName(LPCWSTR, LPWSTR, DWORD);
HRESULT WINAPI FilterGetInformation(HFILTER, FILTER_INFORMATION_CLASS, LPVOID, DWORD, LPDWORD);
HRESULT WINAPI FilterGetMessage(HANDLE, PFILTER_MESSAGE_HEADER, DWORD, struct _OVERLAPPED *);
HRESULT WINAPI FilterInstanceClose(HFILTER_INSTANCE);
HRESULT WINAPI FilterInstanceCreate(LPCWSTR, LPCWSTR, LPCWSTR, HFILTER_INSTANCE *);
HRESULT WINAPI FilterInstanceFindClose(HANDLE);
HRESULT WINAPI FilterInstanceFindFirst(LPCWSTR, INSTANCE_INFORMATION_CLASS, LPVOID, DWORD, LPDWORD, LPHANDLE);
HRESULT WINAPI FilterInstanceFindNext(HANDLE, INSTANCE_INFORMATION_CLASS, LPVOID, DWORD, LPDWORD);
HRESULT WINAPI FilterInstanceGetInformation(HFILTER_INSTANCE, INSTANCE_INFORMATION_CLASS, LPVOID, DWORD, LPDWORD);
HRESULT WINAPI FilterLoad(LPCWSTR);
HRESULT WINAPI FilterReplyMessage(HANDLE, PFILTER_REPLY_HEADER, DWORD);
HRESULT WINAPI FilterSendMessage(HANDLE, LPVOID, DWORD, LPVOID, DWORD, LPDWORD);
HRESULT WINAPI FilterUnload(LPCWSTR);
HRESULT WINAPI FilterVolumeClose(HANDLE);
HRESULT WINAPI FilterVolumeFindClose(HANDLE);
HRESULT WINAPI FilterVolumeFindFirst(FILTER_VOLUME_INFORMATION_CLASS, LPVOID, DWORD, LPDWORD, PHANDLE);
HRESULT WINAPI FilterVolumeFindNext(HANDLE, FILTER_VOLUME_INFORMATION_CLASS, LPVOID, DWORD, LPDWORD);
HRESULT WINAPI FilterVolumeInstanceFindClose(HANDLE);
HRESULT WINAPI FilterVolumeInstanceFindFirst(LPCWSTR, INSTANCE_INFORMATION_CLASS, LPVOID, DWORD, LPDWORD, LPHANDLE);
HRESULT WINAPI FilterVolumeInstanceFindNext(HANDLE, INSTANCE_INFORMATION_CLASS, LPVOID, DWORD, LPDWORD);

#ifdef __cplusplus
}
#endif

#endif
