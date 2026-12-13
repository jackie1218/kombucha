/*
 * Copyright (C) 2022 Mohamad Al-Jaf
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
#include "winusb.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(winusb);

/***********************************************************************
 *           WinUsb_Initialize (winusb.@)
 */
BOOL WINAPI WinUsb_Initialize(HANDLE device_handle, PWINUSB_INTERFACE_HANDLE interface_handle)
{
    FIXME("(%p, %p) - stub\n", device_handle, interface_handle);
    if (!interface_handle)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *interface_handle = NULL;
    if (!device_handle || device_handle == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_Free (winusb.@)
 */
BOOL WINAPI WinUsb_Free(WINUSB_INTERFACE_HANDLE handle)
{
    FIXME("(%p) - stub\n", handle);
    return TRUE;
}

/***********************************************************************
 *           WinUsb_GetAssociatedInterface (winusb.@)
 */
BOOL WINAPI WinUsb_GetAssociatedInterface(WINUSB_INTERFACE_HANDLE handle, UCHAR index,
        PWINUSB_INTERFACE_HANDLE associated_handle)
{
    FIXME("(%p, %u, %p) - stub\n", handle, index, associated_handle);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!associated_handle)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *associated_handle = NULL;
    SetLastError(ERROR_NO_MORE_ITEMS);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_GetDescriptor (winusb.@)
 */
BOOL WINAPI WinUsb_GetDescriptor(WINUSB_INTERFACE_HANDLE handle, UCHAR type, UCHAR index,
        USHORT lang_id, PUCHAR buffer, ULONG buffer_len, PULONG transferred)
{
    FIXME("(%p, %#x, %u, %#x, %p, %lu, %p) - stub\n",
            handle, type, index, lang_id, buffer, buffer_len, transferred);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (transferred) *transferred = 0;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_QueryInterfaceSettings (winusb.@)
 */
BOOL WINAPI WinUsb_QueryInterfaceSettings(WINUSB_INTERFACE_HANDLE handle, UCHAR alt_setting,
        PUSB_INTERFACE_DESCRIPTOR descriptor)
{
    FIXME("(%p, %u, %p) - stub\n", handle, alt_setting, descriptor);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!descriptor)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NO_MORE_ITEMS);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_QueryDeviceInformation (winusb.@)
 */
BOOL WINAPI WinUsb_QueryDeviceInformation(WINUSB_INTERFACE_HANDLE handle, ULONG info_type,
        PULONG buffer_len, PVOID buffer)
{
    FIXME("(%p, %#lx, %p, %p) - stub\n", handle, info_type, buffer_len, buffer);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!buffer_len || !buffer)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_SetCurrentAlternateSetting (winusb.@)
 */
BOOL WINAPI WinUsb_SetCurrentAlternateSetting(WINUSB_INTERFACE_HANDLE handle, UCHAR setting)
{
    FIXME("(%p, %u) - stub\n", handle, setting);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_SetCurrentAlternateSettingAsync (winusb.@)
 */
BOOL WINAPI WinUsb_SetCurrentAlternateSettingAsync(WINUSB_INTERFACE_HANDLE handle, UCHAR setting,
        LPOVERLAPPED overlapped)
{
    FIXME("(%p, %u, %p) - stub\n", handle, setting, overlapped);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_GetCurrentAlternateSetting (winusb.@)
 */
BOOL WINAPI WinUsb_GetCurrentAlternateSetting(WINUSB_INTERFACE_HANDLE handle, PUCHAR setting)
{
    FIXME("(%p, %p) - stub\n", handle, setting);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!setting)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_QueryPipe (winusb.@)
 */
BOOL WINAPI WinUsb_QueryPipe(WINUSB_INTERFACE_HANDLE handle, UCHAR alt_setting, UCHAR pipe_index,
        PWINUSB_PIPE_INFORMATION pipe_info)
{
    FIXME("(%p, %u, %u, %p) - stub\n", handle, alt_setting, pipe_index, pipe_info);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!pipe_info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NO_MORE_ITEMS);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_QueryPipeEx (winusb.@)
 */
BOOL WINAPI WinUsb_QueryPipeEx(WINUSB_INTERFACE_HANDLE handle, UCHAR alt_setting, UCHAR pipe_index,
        PWINUSB_PIPE_INFORMATION_EX pipe_info)
{
    FIXME("(%p, %u, %u, %p) - stub\n", handle, alt_setting, pipe_index, pipe_info);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!pipe_info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NO_MORE_ITEMS);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_SetPipePolicy (winusb.@)
 */
BOOL WINAPI WinUsb_SetPipePolicy(WINUSB_INTERFACE_HANDLE handle, UCHAR pipe_id, ULONG policy_type,
        ULONG value_len, PVOID value)
{
    FIXME("(%p, %#x, %#lx, %lu, %p) - stub\n", handle, pipe_id, policy_type, value_len, value);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!value)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_GetPipePolicy (winusb.@)
 */
BOOL WINAPI WinUsb_GetPipePolicy(WINUSB_INTERFACE_HANDLE handle, UCHAR pipe_id, ULONG policy_type,
        PULONG value_len, PVOID value)
{
    FIXME("(%p, %#x, %#lx, %p, %p) - stub\n", handle, pipe_id, policy_type, value_len, value);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!value_len || !value)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_ReadPipe (winusb.@)
 */
BOOL WINAPI WinUsb_ReadPipe(WINUSB_INTERFACE_HANDLE handle, UCHAR pipe_id, PUCHAR buffer,
        ULONG buffer_len, PULONG transferred, LPOVERLAPPED overlapped)
{
    FIXME("(%p, %#x, %p, %lu, %p, %p) - stub\n",
            handle, pipe_id, buffer, buffer_len, transferred, overlapped);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (transferred) *transferred = 0;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_WritePipe (winusb.@)
 */
BOOL WINAPI WinUsb_WritePipe(WINUSB_INTERFACE_HANDLE handle, UCHAR pipe_id, PUCHAR buffer,
        ULONG buffer_len, PULONG transferred, LPOVERLAPPED overlapped)
{
    FIXME("(%p, %#x, %p, %lu, %p, %p) - stub\n",
            handle, pipe_id, buffer, buffer_len, transferred, overlapped);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (transferred) *transferred = 0;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_ControlTransfer (winusb.@)
 */
BOOL WINAPI WinUsb_ControlTransfer(WINUSB_INTERFACE_HANDLE handle, WINUSB_SETUP_PACKET setup_packet,
        PUCHAR buffer, ULONG buffer_len, PULONG transferred, LPOVERLAPPED overlapped)
{
    FIXME("(%p, {%#x, %#x, %#x, %#x, %u}, %p, %lu, %p, %p) - stub\n",
            handle, setup_packet.RequestType, setup_packet.Request,
            setup_packet.Value, setup_packet.Index, setup_packet.Length,
            buffer, buffer_len, transferred, overlapped);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (transferred) *transferred = 0;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_ResetPipe (winusb.@)
 */
BOOL WINAPI WinUsb_ResetPipe(WINUSB_INTERFACE_HANDLE handle, UCHAR pipe_id)
{
    FIXME("(%p, %#x) - stub\n", handle, pipe_id);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_ResetPipeAsync (winusb.@)
 */
BOOL WINAPI WinUsb_ResetPipeAsync(WINUSB_INTERFACE_HANDLE handle, UCHAR pipe_id, LPOVERLAPPED overlapped)
{
    FIXME("(%p, %#x, %p) - stub\n", handle, pipe_id, overlapped);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_AbortPipe (winusb.@)
 */
BOOL WINAPI WinUsb_AbortPipe(WINUSB_INTERFACE_HANDLE handle, UCHAR pipe_id)
{
    FIXME("(%p, %#x) - stub\n", handle, pipe_id);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_AbortPipeAsync (winusb.@)
 */
BOOL WINAPI WinUsb_AbortPipeAsync(WINUSB_INTERFACE_HANDLE handle, UCHAR pipe_id, LPOVERLAPPED overlapped)
{
    FIXME("(%p, %#x, %p) - stub\n", handle, pipe_id, overlapped);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_FlushPipe (winusb.@)
 */
BOOL WINAPI WinUsb_FlushPipe(WINUSB_INTERFACE_HANDLE handle, UCHAR pipe_id)
{
    FIXME("(%p, %#x) - stub\n", handle, pipe_id);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_SetPowerPolicy (winusb.@)
 */
BOOL WINAPI WinUsb_SetPowerPolicy(WINUSB_INTERFACE_HANDLE handle, ULONG policy_type,
        ULONG value_len, PVOID value)
{
    FIXME("(%p, %#lx, %lu, %p) - stub\n", handle, policy_type, value_len, value);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!value)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_GetPowerPolicy (winusb.@)
 */
BOOL WINAPI WinUsb_GetPowerPolicy(WINUSB_INTERFACE_HANDLE handle, ULONG policy_type,
        PULONG value_len, PVOID value)
{
    FIXME("(%p, %#lx, %p, %p) - stub\n", handle, policy_type, value_len, value);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!value_len || !value)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_GetOverlappedResult (winusb.@)
 */
BOOL WINAPI WinUsb_GetOverlappedResult(WINUSB_INTERFACE_HANDLE handle, LPOVERLAPPED overlapped,
        LPDWORD transferred, BOOL wait)
{
    FIXME("(%p, %p, %p, %d) - stub\n", handle, overlapped, transferred, wait);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!overlapped || !transferred)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *transferred = 0;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_ParseDescriptors (winusb.@)
 */
PUSB_COMMON_DESCRIPTOR WINAPI WinUsb_ParseDescriptors(PVOID buffer, ULONG total_length,
        PVOID start_pos, LONG descriptor_type)
{
    const BYTE *base = buffer;
    const BYTE *end = base + total_length;
    const BYTE *cur = start_pos;

    TRACE("(%p, %lu, %p, %ld)\n", buffer, total_length, start_pos, descriptor_type);

    if (!buffer || !start_pos || cur < base || cur >= end)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    while (cur + sizeof(USB_COMMON_DESCRIPTOR) <= end)
    {
        const USB_COMMON_DESCRIPTOR *desc = (const USB_COMMON_DESCRIPTOR *)cur;

        if (desc->bLength < sizeof(USB_COMMON_DESCRIPTOR) || cur + desc->bLength > end)
            break;
        if (descriptor_type == -1 || desc->bDescriptorType == descriptor_type)
            return (PUSB_COMMON_DESCRIPTOR)desc;
        cur += desc->bLength;
    }

    return NULL;
}

/***********************************************************************
 *           WinUsb_ParseConfigurationDescriptor (winusb.@)
 */
PUSB_INTERFACE_DESCRIPTOR WINAPI WinUsb_ParseConfigurationDescriptor(
        PUSB_CONFIGURATION_DESCRIPTOR config_desc, PVOID start_pos, LONG iface_num,
        LONG alt_setting, LONG iface_class, LONG iface_subclass, LONG iface_protocol)
{
    const BYTE *base;
    const BYTE *end;
    const BYTE *cur;

    TRACE("(%p, %p, %ld, %ld, %ld, %ld, %ld)\n", config_desc, start_pos,
            iface_num, alt_setting, iface_class, iface_subclass, iface_protocol);

    if (!config_desc || !start_pos)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    base = (const BYTE *)config_desc;
    end = base + config_desc->wTotalLength;
    cur = start_pos;

    while (cur >= base && cur < end)
    {
        PUSB_COMMON_DESCRIPTOR common = WinUsb_ParseDescriptors(config_desc,
                config_desc->wTotalLength, (PVOID)cur, USB_INTERFACE_DESCRIPTOR_TYPE);
        PUSB_INTERFACE_DESCRIPTOR iface;

        if (!common)
            return NULL;
        if (common->bLength < sizeof(USB_INTERFACE_DESCRIPTOR))
            return NULL;

        iface = (PUSB_INTERFACE_DESCRIPTOR)common;
        if ((iface_num == -1 || iface->bInterfaceNumber == iface_num) &&
            (alt_setting == -1 || iface->bAlternateSetting == alt_setting) &&
            (iface_class == -1 || iface->bInterfaceClass == iface_class) &&
            (iface_subclass == -1 || iface->bInterfaceSubClass == iface_subclass) &&
            (iface_protocol == -1 || iface->bInterfaceProtocol == iface_protocol))
            return iface;

        cur = (const BYTE *)common + common->bLength;
    }

    return NULL;
}

/***********************************************************************
 *           WinUsb_GetCurrentFrameNumber (winusb.@)
 */
BOOL WINAPI WinUsb_GetCurrentFrameNumber(WINUSB_INTERFACE_HANDLE handle,
        PULONG frame_number, LARGE_INTEGER *timestamp)
{
    FIXME("(%p, %p, %p) - stub\n", handle, frame_number, timestamp);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!frame_number || !timestamp)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_GetAdjustedFrameNumber (winusb.@)
 */
BOOL WINAPI WinUsb_GetAdjustedFrameNumber(PULONG frame_number, LARGE_INTEGER timestamp)
{
    LARGE_INTEGER now, freq;

    TRACE("(%p, %I64d)\n", frame_number, timestamp.QuadPart);

    if (!frame_number)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (QueryPerformanceCounter(&now) && QueryPerformanceFrequency(&freq) && freq.QuadPart > 0)
    {
        LONGLONG delta_ms = ((now.QuadPart - timestamp.QuadPart) * 1000) / freq.QuadPart;
        if (delta_ms > 0)
            *frame_number += (ULONG)delta_ms;
    }
    return TRUE;
}

/***********************************************************************
 *           WinUsb_RegisterIsochBuffer (winusb.@)
 */
BOOL WINAPI WinUsb_RegisterIsochBuffer(WINUSB_INTERFACE_HANDLE handle, UCHAR pipe_id,
        PUCHAR buffer, ULONG buffer_len, PWINUSB_ISOCH_BUFFER_HANDLE isoch_handle)
{
    FIXME("(%p, %#x, %p, %lu, %p) - stub\n", handle, pipe_id, buffer, buffer_len, isoch_handle);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!buffer || !buffer_len || !isoch_handle)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *isoch_handle = NULL;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_UnregisterIsochBuffer (winusb.@)
 */
BOOL WINAPI WinUsb_UnregisterIsochBuffer(WINUSB_ISOCH_BUFFER_HANDLE isoch_handle)
{
    FIXME("(%p) - stub\n", isoch_handle);
    if (!isoch_handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

/***********************************************************************
 *           WinUsb_WriteIsochPipe (winusb.@)
 */
BOOL WINAPI WinUsb_WriteIsochPipe(WINUSB_ISOCH_BUFFER_HANDLE isoch_handle, ULONG offset,
        ULONG length, PULONG frame_number, LPOVERLAPPED overlapped)
{
    FIXME("(%p, %lu, %lu, %p, %p) - stub\n", isoch_handle, offset, length, frame_number, overlapped);
    if (!isoch_handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_ReadIsochPipe (winusb.@)
 */
BOOL WINAPI WinUsb_ReadIsochPipe(WINUSB_ISOCH_BUFFER_HANDLE isoch_handle, ULONG offset,
        ULONG length, PULONG frame_number, ULONG num_packets,
        PUSBD_ISO_PACKET_DESCRIPTOR packet_descs, LPOVERLAPPED overlapped)
{
    FIXME("(%p, %lu, %lu, %p, %lu, %p, %p) - stub\n",
            isoch_handle, offset, length, frame_number, num_packets, packet_descs, overlapped);
    if (!isoch_handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_WriteIsochPipeAsap (winusb.@)
 */
BOOL WINAPI WinUsb_WriteIsochPipeAsap(WINUSB_ISOCH_BUFFER_HANDLE isoch_handle, ULONG offset,
        ULONG length, BOOL continue_stream, LPOVERLAPPED overlapped)
{
    FIXME("(%p, %lu, %lu, %d, %p) - stub\n", isoch_handle, offset, length, continue_stream, overlapped);
    if (!isoch_handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_ReadIsochPipeAsap (winusb.@)
 */
BOOL WINAPI WinUsb_ReadIsochPipeAsap(WINUSB_ISOCH_BUFFER_HANDLE isoch_handle, ULONG offset,
        ULONG length, BOOL continue_stream, ULONG num_packets,
        PUSBD_ISO_PACKET_DESCRIPTOR packet_descs, LPOVERLAPPED overlapped)
{
    FIXME("(%p, %lu, %lu, %d, %lu, %p, %p) - stub\n",
            isoch_handle, offset, length, continue_stream, num_packets, packet_descs, overlapped);
    if (!isoch_handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_StartTrackingForTimeSync (winusb.@)
 */
BOOL WINAPI WinUsb_StartTrackingForTimeSync(WINUSB_INTERFACE_HANDLE handle,
        PUSB_START_TRACKING_FOR_TIME_SYNC_INFORMATION info)
{
    FIXME("(%p, %p) - stub\n", handle, info);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_GetCurrentFrameNumberAndQpc (winusb.@)
 */
BOOL WINAPI WinUsb_GetCurrentFrameNumberAndQpc(WINUSB_INTERFACE_HANDLE handle,
        PUSB_FRAME_NUMBER_AND_QPC_FOR_TIME_SYNC_INFORMATION info)
{
    FIXME("(%p, %p) - stub\n", handle, info);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *           WinUsb_StopTrackingForTimeSync (winusb.@)
 */
BOOL WINAPI WinUsb_StopTrackingForTimeSync(WINUSB_INTERFACE_HANDLE handle,
        PUSB_STOP_TRACKING_FOR_TIME_SYNC_INFORMATION info)
{
    FIXME("(%p, %p) - stub\n", handle, info);
    if (!handle)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}
