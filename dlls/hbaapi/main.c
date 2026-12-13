/*
 * SNIA Fibre Channel HBA & SM-HBA API (hbaapi.dll)
 *
 * Copyright 2026 Wine Contributors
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(hbaapi);

typedef UINT32 HBA_UINT32;
typedef UINT64 HBA_UINT64;
typedef UINT8  HBA_UINT8;
typedef BYTE   HBA_BOOLEAN;
typedef UINT32 HBA_HANDLE;
typedef UINT32 HBA_STATUS;
typedef PVOID  HBA_CALLBACKHANDLE;

typedef struct HBA_wwn
{
    HBA_UINT8 wwn[8];
} HBA_WWN;

typedef struct HBA_LibraryAttributes
{
    HBA_BOOLEAN final;
    char LibPath[256];
    char VName[256];
    char VVersion[256];
    int build_date[9];
} HBA_LIBRARYATTRIBUTES;

typedef struct SMHBA_LibraryAttributes
{
    char LibPath[256];
    char VName[256];
    char VVersion[256];
    int build_date[9];
} SMHBA_LIBRARYATTRIBUTES;

#define HBA_STATUS_OK                   0
#define HBA_STATUS_ERROR                1
#define HBA_STATUS_ERROR_NOT_SUPPORTED  2
#define HBA_STATUS_ERROR_INVALID_HANDLE 3
#define HBA_STATUS_ERROR_ARG            4
#define HBA_STATUS_ERROR_ILLEGAL_WWN    5
#define HBA_STATUS_ERROR_ILLEGAL_INDEX  6

#define HBA_HANDLE_INVALID              0
#define HBA_MAX_CALLBACKS               64

struct hba_callback_entry
{
    BOOL used;
    PVOID callback;
    PVOID user_data;
};

static CRITICAL_SECTION hba_cs;
static CRITICAL_SECTION_DEBUG hba_cs_debug =
{
    0, 0, &hba_cs,
    { &hba_cs_debug.ProcessLocksList, &hba_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": hba_cs") }
};
static CRITICAL_SECTION hba_cs = { &hba_cs_debug, -1, 0, 0, 0, 0 };

static LONG hba_load_count = 0;
static struct hba_callback_entry callback_table[HBA_MAX_CALLBACKS];

static HBA_STATUS register_callback(PVOID callback, PVOID user_data, HBA_CALLBACKHANDLE *out_handle)
{
    ULONG_PTR i;

    if (!callback || !out_handle)
        return HBA_STATUS_ERROR_ARG;

    EnterCriticalSection(&hba_cs);
    for (i = 0; i < ARRAY_SIZE(callback_table); i++)
    {
        if (!callback_table[i].used)
        {
            callback_table[i].used = TRUE;
            callback_table[i].callback = callback;
            callback_table[i].user_data = user_data;
            *out_handle = (HBA_CALLBACKHANDLE)(i + 1);
            LeaveCriticalSection(&hba_cs);
            return HBA_STATUS_OK;
        }
    }
    LeaveCriticalSection(&hba_cs);
    return HBA_STATUS_ERROR;
}

HBA_UINT32 CDECL HBA_GetVersion(void)
{
    TRACE("()\n");
    return 2;
}

HBA_UINT32 CDECL SMHBA_GetVersion(void)
{
    TRACE("()\n");
    return 1;
}

HBA_STATUS CDECL HBA_LoadLibrary(void)
{
    TRACE("()\n");
    InterlockedIncrement(&hba_load_count);
    return HBA_STATUS_OK;
}

HBA_STATUS CDECL HBA_FreeLibrary(void)
{
    TRACE("()\n");
    if (hba_load_count > 0)
        InterlockedDecrement(&hba_load_count);
    return HBA_STATUS_OK;
}

HBA_STATUS CDECL HBA_RegisterLibrary(PVOID entrypoints)
{
    TRACE("(%p)\n", entrypoints);
    if (!entrypoints) return HBA_STATUS_ERROR_ARG;
    return HBA_STATUS_OK;
}

HBA_STATUS CDECL HBA_RegisterLibraryV2(PVOID entrypoints)
{
    TRACE("(%p)\n", entrypoints);
    if (!entrypoints) return HBA_STATUS_ERROR_ARG;
    return HBA_STATUS_OK;
}

HBA_STATUS CDECL SMHBA_RegisterLibrary(PVOID entrypoints)
{
    TRACE("(%p)\n", entrypoints);
    if (!entrypoints) return HBA_STATUS_ERROR_ARG;
    return HBA_STATUS_OK;
}

HBA_UINT32 CDECL HBA_GetNumberOfAdapters(void)
{
    TRACE("()\n");
    return 0;
}

VOID CDECL HBA_RefreshAdapterConfiguration(void)
{
    TRACE("()\n");
}

HBA_UINT32 CDECL HBA_GetWrapperLibraryAttributes(HBA_LIBRARYATTRIBUTES *attributes)
{
    TRACE("(%p)\n", attributes);
    if (!attributes) return 0;

    memset(attributes, 0, sizeof(*attributes));
    attributes->final = TRUE;
    lstrcpynA(attributes->LibPath, "hbaapi.dll", sizeof(attributes->LibPath));
    lstrcpynA(attributes->VName, "Wine", sizeof(attributes->VName));
    lstrcpynA(attributes->VVersion, "2.0", sizeof(attributes->VVersion));
    return 2;
}

HBA_STATUS CDECL SMHBA_GetWrapperLibraryAttributes(SMHBA_LIBRARYATTRIBUTES *attributes)
{
    TRACE("(%p)\n", attributes);
    if (!attributes) return HBA_STATUS_ERROR_ARG;

    memset(attributes, 0, sizeof(*attributes));
    lstrcpynA(attributes->LibPath, "hbaapi.dll", sizeof(attributes->LibPath));
    lstrcpynA(attributes->VName, "Wine", sizeof(attributes->VName));
    lstrcpynA(attributes->VVersion, "1.0", sizeof(attributes->VVersion));
    return HBA_STATUS_OK;
}

HBA_UINT32 CDECL HBA_GetVendorLibraryAttributes(HBA_UINT32 adapter_index, HBA_LIBRARYATTRIBUTES *attributes)
{
    FIXME("(%u, %p): stub\n", adapter_index, attributes);
    return 0;
}

HBA_STATUS CDECL SMHBA_GetVendorLibraryAttributes(HBA_UINT32 adapter_index, SMHBA_LIBRARYATTRIBUTES *attributes)
{
    FIXME("(%u, %p): stub\n", adapter_index, attributes);
    return HBA_STATUS_ERROR_ILLEGAL_INDEX;
}

HBA_STATUS CDECL HBA_GetAdapterName(HBA_UINT32 adapter_index, char *adapter_name)
{
    TRACE("(%u, %p)\n", adapter_index, adapter_name);
    return HBA_STATUS_ERROR_ILLEGAL_INDEX;
}

HBA_STATUS WINAPI HbaGetAdapterNameByDeviceInstanceId(char *adapter_name, LPCWSTR device_instance_id)
{
    FIXME("(%p, %s): stub\n", adapter_name, debugstr_w(device_instance_id));
    if (!adapter_name || !device_instance_id) return HBA_STATUS_ERROR_ARG;
    return HBA_STATUS_ERROR_ILLEGAL_INDEX;
}

HBA_HANDLE CDECL HBA_OpenAdapter(char *adapter_name)
{
    FIXME("(%s): stub\n", debugstr_a(adapter_name));
    return HBA_HANDLE_INVALID;
}

HBA_STATUS CDECL HBA_OpenAdapterByWWN(HBA_HANDLE *handle, HBA_WWN wwn)
{
    FIXME("(%p, %p): stub\n", handle, &wwn);
    if (!handle) return HBA_STATUS_ERROR_ARG;
    *handle = HBA_HANDLE_INVALID;
    return HBA_STATUS_ERROR_ILLEGAL_WWN;
}

VOID CDECL HBA_CloseAdapter(HBA_HANDLE handle)
{
    TRACE("(%u)\n", handle);
}

VOID CDECL HBA_RefreshInformation(HBA_HANDLE handle)
{
    TRACE("(%u)\n", handle);
}

VOID CDECL HBA_ResetStatistics(HBA_HANDLE handle, HBA_UINT32 port_index)
{
    TRACE("(%u, %u)\n", handle, port_index);
}

HBA_STATUS CDECL HBA_RegisterForAdapterAddEvents(PVOID callback, PVOID user_data,
                                                 HBA_CALLBACKHANDLE *cb_handle)
{
    TRACE("(%p, %p, %p)\n", callback, user_data, cb_handle);
    return register_callback(callback, user_data, cb_handle);
}

HBA_STATUS CDECL SMHBA_RegisterForAdapterAddEvents(PVOID callback, PVOID user_data,
                                                   HBA_CALLBACKHANDLE *cb_handle)
{
    TRACE("(%p, %p, %p)\n", callback, user_data, cb_handle);
    return register_callback(callback, user_data, cb_handle);
}

HBA_STATUS CDECL HBA_RemoveCallback(HBA_CALLBACKHANDLE cb_handle)
{
    ULONG_PTR idx = (ULONG_PTR)cb_handle - 1;

    TRACE("(%p)\n", cb_handle);

    EnterCriticalSection(&hba_cs);
    if (idx < ARRAY_SIZE(callback_table) && callback_table[idx].used)
    {
        memset(&callback_table[idx], 0, sizeof(callback_table[idx]));
        LeaveCriticalSection(&hba_cs);
        return HBA_STATUS_OK;
    }
    LeaveCriticalSection(&hba_cs);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_RegisterForAdapterEvents(PVOID callback, PVOID user_data,
                                              HBA_HANDLE handle, HBA_CALLBACKHANDLE *cb_handle)
{
    FIXME("(%p, %p, %u, %p): stub\n", callback, user_data, handle, cb_handle);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_RegisterForAdapterPortEvents(PVOID callback, PVOID user_data,
                                                  HBA_HANDLE handle, HBA_WWN port_wwn,
                                                  HBA_CALLBACKHANDLE *cb_handle)
{
    FIXME("(%p, %p, %u, %p, %p): stub\n", callback, user_data, handle, &port_wwn, cb_handle);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_RegisterForAdapterPortStatEvents(PVOID callback, PVOID user_data,
                                                      HBA_HANDLE handle, HBA_WWN port_wwn,
                                                      PVOID stats, HBA_UINT32 stat_type,
                                                      HBA_CALLBACKHANDLE *cb_handle)
{
    FIXME("(%p, %p, %u, %p, %p, %u, %p): stub\n", callback, user_data, handle, &port_wwn,
          stats, stat_type, cb_handle);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_RegisterForLinkEvents(PVOID callback, PVOID user_data, PVOID context,
                                           HBA_UINT32 context_size, HBA_HANDLE handle,
                                           HBA_CALLBACKHANDLE *cb_handle)
{
    FIXME("(%p, %p, %p, %u, %u, %p): stub\n", callback, user_data, context, context_size,
          handle, cb_handle);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_RegisterForTargetEvents(PVOID callback, PVOID user_data, HBA_HANDLE handle,
                                             HBA_WWN hba_port_wwn, HBA_WWN discovered_port_wwn,
                                             HBA_UINT32 all_targets, HBA_CALLBACKHANDLE *cb_handle)
{
    FIXME("(%p, %p, %u, %p, %p, %u, %p): stub\n", callback, user_data, handle, &hba_port_wwn,
          &discovered_port_wwn, all_targets, cb_handle);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetAdapterAttributes(HBA_HANDLE handle, PVOID attributes)
{
    FIXME("(%u, %p): stub\n", handle, attributes);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetAdapterPortAttributes(HBA_HANDLE handle, HBA_UINT32 port_index, PVOID attributes)
{
    FIXME("(%u, %u, %p): stub\n", handle, port_index, attributes);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetBindingCapability(HBA_HANDLE handle, HBA_WWN hba_port_wwn, PVOID flags)
{
    FIXME("(%u, %p, %p): stub\n", handle, &hba_port_wwn, flags);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetBindingSupport(HBA_HANDLE handle, HBA_WWN hba_port_wwn, PVOID flags)
{
    FIXME("(%u, %p, %p): stub\n", handle, &hba_port_wwn, flags);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SetBindingSupport(HBA_HANDLE handle, HBA_WWN hba_port_wwn, HBA_UINT32 flags)
{
    FIXME("(%u, %p, %#x): stub\n", handle, &hba_port_wwn, flags);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetDiscoveredPortAttributes(HBA_HANDLE handle, HBA_UINT32 port_index,
                                                 HBA_UINT32 discovered_index, PVOID attributes)
{
    FIXME("(%u, %u, %u, %p): stub\n", handle, port_index, discovered_index, attributes);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetEventBuffer(HBA_HANDLE handle, PVOID event_buffer, HBA_UINT32 *event_count)
{
    FIXME("(%u, %p, %p): stub\n", handle, event_buffer, event_count);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetFC4Statistics(HBA_HANDLE handle, HBA_WWN port_wwn, HBA_UINT8 fc4_type, PVOID stats)
{
    FIXME("(%u, %p, %u, %p): stub\n", handle, &port_wwn, fc4_type, stats);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetFCPStatistics(HBA_HANDLE handle, PVOID luid, PVOID stats)
{
    FIXME("(%u, %p, %p): stub\n", handle, luid, stats);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetFcpPersistentBinding(HBA_HANDLE handle, PVOID binding)
{
    FIXME("(%u, %p): stub\n", handle, binding);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetFcpTargetMapping(HBA_HANDLE handle, PVOID mapping)
{
    FIXME("(%u, %p): stub\n", handle, mapping);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetFcpTargetMappingV2(HBA_HANDLE handle, HBA_WWN hba_port_wwn, PVOID mapping)
{
    FIXME("(%u, %p, %p): stub\n", handle, &hba_port_wwn, mapping);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetPersistentBindingV2(HBA_HANDLE handle, HBA_WWN hba_port_wwn, PVOID binding)
{
    FIXME("(%u, %p, %p): stub\n", handle, &hba_port_wwn, binding);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SetPersistentBindingV2(HBA_HANDLE handle, HBA_WWN hba_port_wwn, PVOID binding)
{
    FIXME("(%u, %p, %p): stub\n", handle, &hba_port_wwn, binding);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_RemovePersistentBinding(HBA_HANDLE handle, HBA_WWN hba_port_wwn, PVOID binding)
{
    FIXME("(%u, %p, %p): stub\n", handle, &hba_port_wwn, binding);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_RemoveAllPersistentBindings(HBA_HANDLE handle, HBA_WWN hba_port_wwn)
{
    FIXME("(%u, %p): stub\n", handle, &hba_port_wwn);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetPortAttributesByWWN(HBA_HANDLE handle, HBA_WWN port_wwn, PVOID attributes)
{
    FIXME("(%u, %p, %p): stub\n", handle, &port_wwn, attributes);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetPortStatistics(HBA_HANDLE handle, HBA_UINT32 port_index, PVOID stats)
{
    FIXME("(%u, %u, %p): stub\n", handle, port_index, stats);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_GetRNIDMgmtInfo(HBA_HANDLE handle, PVOID info)
{
    FIXME("(%u, %p): stub\n", handle, info);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SetRNIDMgmtInfo(HBA_HANDLE handle, PVOID info)
{
    FIXME("(%u, %p): stub\n", handle, info);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_ScsiInquiryV2(HBA_HANDLE handle, HBA_WWN hba_port_wwn, HBA_WWN discovered_port_wwn,
                                   HBA_UINT64 fc_lun, HBA_UINT8 cdb_byte1, HBA_UINT8 cdb_byte2,
                                   PVOID resp_buf, HBA_UINT32 *resp_size, HBA_UINT8 *scsi_status,
                                   PVOID sense_buf, HBA_UINT32 *sense_size)
{
    FIXME("(%u, %p, %p, %s, %#x, %#x, %p, %p, %p, %p, %p): stub\n", handle, &hba_port_wwn,
          &discovered_port_wwn, wine_dbgstr_longlong(fc_lun), cdb_byte1, cdb_byte2,
          resp_buf, resp_size, scsi_status, sense_buf, sense_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_ScsiReadCapacityV2(HBA_HANDLE handle, HBA_WWN hba_port_wwn,
                                        HBA_WWN discovered_port_wwn, HBA_UINT64 fc_lun,
                                        PVOID resp_buf, HBA_UINT32 *resp_size, HBA_UINT8 *scsi_status,
                                        PVOID sense_buf, HBA_UINT32 *sense_size)
{
    FIXME("(%u, %p, %p, %s, %p, %p, %p, %p, %p): stub\n", handle, &hba_port_wwn,
          &discovered_port_wwn, wine_dbgstr_longlong(fc_lun), resp_buf, resp_size,
          scsi_status, sense_buf, sense_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_ScsiReportLUNsV2(HBA_HANDLE handle, HBA_WWN hba_port_wwn,
                                      HBA_WWN discovered_port_wwn, PVOID resp_buf,
                                      HBA_UINT32 *resp_size, HBA_UINT8 *scsi_status,
                                      PVOID sense_buf, HBA_UINT32 *sense_size)
{
    FIXME("(%u, %p, %p, %p, %p, %p, %p, %p): stub\n", handle, &hba_port_wwn,
          &discovered_port_wwn, resp_buf, resp_size, scsi_status, sense_buf, sense_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SendCTPassThru(HBA_HANDLE handle, PVOID req_buf, HBA_UINT32 req_size,
                                    PVOID resp_buf, HBA_UINT32 resp_size)
{
    FIXME("(%u, %p, %u, %p, %u): stub\n", handle, req_buf, req_size, resp_buf, resp_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SendCTPassThruV2(HBA_HANDLE handle, HBA_WWN hba_port_wwn, PVOID req_buf,
                                      HBA_UINT32 req_size, PVOID resp_buf, HBA_UINT32 *resp_size)
{
    FIXME("(%u, %p, %p, %u, %p, %p): stub\n", handle, &hba_port_wwn, req_buf, req_size,
          resp_buf, resp_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SendLIRR(HBA_HANDLE handle, HBA_WWN source_wwn, HBA_WWN dest_wwn,
                              HBA_UINT8 function, HBA_UINT8 type, PVOID resp_buf, HBA_UINT32 *resp_size)
{
    FIXME("(%u, %p, %p, %u, %u, %p, %p): stub\n", handle, &source_wwn, &dest_wwn,
          function, type, resp_buf, resp_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SendRLS(HBA_HANDLE handle, HBA_WWN hba_port_wwn, HBA_WWN dest_wwn,
                             PVOID resp_buf, HBA_UINT32 *resp_size)
{
    FIXME("(%u, %p, %p, %p, %p): stub\n", handle, &hba_port_wwn, &dest_wwn, resp_buf, resp_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SendRNID(HBA_HANDLE handle, HBA_WWN wwn, HBA_UINT32 wwn_type,
                              PVOID resp_buf, HBA_UINT32 *resp_size)
{
    FIXME("(%u, %p, %u, %p, %p): stub\n", handle, &wwn, wwn_type, resp_buf, resp_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SendRNIDV2(HBA_HANDLE handle, HBA_WWN hba_port_wwn, HBA_WWN dest_wwn,
                                HBA_UINT32 dest_fcid, HBA_UINT32 node_id_format,
                                PVOID resp_buf, HBA_UINT32 *resp_size)
{
    FIXME("(%u, %p, %p, %#x, %u, %p, %p): stub\n", handle, &hba_port_wwn, &dest_wwn,
          dest_fcid, node_id_format, resp_buf, resp_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SendRPL(HBA_HANDLE handle, HBA_WWN hba_port_wwn, HBA_WWN agent_wwn,
                             HBA_UINT32 agent_domain, HBA_UINT32 port_index,
                             PVOID resp_buf, HBA_UINT32 *resp_size)
{
    FIXME("(%u, %p, %p, %u, %u, %p, %p): stub\n", handle, &hba_port_wwn, &agent_wwn,
          agent_domain, port_index, resp_buf, resp_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SendRPS(HBA_HANDLE handle, HBA_WWN hba_port_wwn, HBA_WWN agent_wwn,
                             HBA_UINT32 agent_domain, HBA_UINT32 object_number,
                             PVOID resp_buf, HBA_UINT32 *resp_size)
{
    FIXME("(%u, %p, %p, %u, %u, %p, %p): stub\n", handle, &hba_port_wwn, &agent_wwn,
          agent_domain, object_number, resp_buf, resp_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SendSRL(HBA_HANDLE handle, HBA_WWN hba_port_wwn, HBA_WWN wwn,
                             HBA_UINT32 domain, PVOID resp_buf, HBA_UINT32 *resp_size)
{
    FIXME("(%u, %p, %p, %u, %p, %p): stub\n", handle, &hba_port_wwn, &wwn, domain,
          resp_buf, resp_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SendReadCapacity(HBA_HANDLE handle, HBA_WWN port_wwn, HBA_UINT64 fc_lun,
                                      PVOID resp_buf, HBA_UINT32 resp_size,
                                      PVOID sense_buf, HBA_UINT32 sense_size)
{
    FIXME("(%u, %p, %s, %p, %u, %p, %u): stub\n", handle, &port_wwn,
          wine_dbgstr_longlong(fc_lun), resp_buf, resp_size, sense_buf, sense_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SendReportLUNs(HBA_HANDLE handle, HBA_WWN port_wwn, PVOID resp_buf,
                                    HBA_UINT32 resp_size, PVOID sense_buf, HBA_UINT32 sense_size)
{
    FIXME("(%u, %p, %p, %u, %p, %u): stub\n", handle, &port_wwn, resp_buf, resp_size,
          sense_buf, sense_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL HBA_SendScsiInquiry(HBA_HANDLE handle, HBA_WWN port_wwn, HBA_UINT64 fc_lun,
                                     HBA_UINT8 evpd, HBA_UINT32 page_code, PVOID resp_buf,
                                     HBA_UINT32 resp_size, PVOID sense_buf, HBA_UINT32 sense_size)
{
    FIXME("(%u, %p, %s, %u, %u, %p, %u, %p, %u): stub\n", handle, &port_wwn,
          wine_dbgstr_longlong(fc_lun), evpd, page_code, resp_buf, resp_size, sense_buf, sense_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetAdapterAttributes(HBA_HANDLE handle, PVOID attributes)
{
    FIXME("(%u, %p): stub\n", handle, attributes);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetAdapterPortAttributes(HBA_HANDLE handle, HBA_UINT32 port_index,
                                                PVOID attributes, PVOID specific_attributes)
{
    FIXME("(%u, %u, %p, %p): stub\n", handle, port_index, attributes, specific_attributes);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetBindingCapability(HBA_HANDLE handle, HBA_WWN hba_port_wwn, PVOID flags)
{
    FIXME("(%u, %p, %p): stub\n", handle, &hba_port_wwn, flags);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetBindingSupport(HBA_HANDLE handle, HBA_WWN hba_port_wwn, PVOID flags)
{
    FIXME("(%u, %p, %p): stub\n", handle, &hba_port_wwn, flags);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_SetBindingSupport(HBA_HANDLE handle, HBA_WWN hba_port_wwn, HBA_UINT32 flags)
{
    FIXME("(%u, %p, %#x): stub\n", handle, &hba_port_wwn, flags);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetDiscoveredPortAttributes(HBA_HANDLE handle, HBA_UINT32 port_index,
                                                   HBA_UINT32 discovered_index, PVOID attributes)
{
    FIXME("(%u, %u, %u, %p): stub\n", handle, port_index, discovered_index, attributes);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetFCPhyAttributes(HBA_HANDLE handle, HBA_UINT32 port_index,
                                          HBA_UINT32 phy_index, PVOID attributes)
{
    FIXME("(%u, %u, %u, %p): stub\n", handle, port_index, phy_index, attributes);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetSASPhyAttributes(HBA_HANDLE handle, HBA_UINT32 port_index,
                                           HBA_UINT32 phy_index, PVOID attributes)
{
    FIXME("(%u, %u, %u, %p): stub\n", handle, port_index, phy_index, attributes);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetLUNStatistics(HBA_HANDLE handle, PVOID luid, PVOID stats)
{
    FIXME("(%u, %p, %p): stub\n", handle, luid, stats);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetNumberOfPorts(HBA_HANDLE handle, HBA_UINT32 *num_ports)
{
    FIXME("(%u, %p): stub\n", handle, num_ports);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetPersistentBinding(HBA_HANDLE handle, HBA_WWN hba_port_wwn,
                                            HBA_WWN domain_port_wwn, PVOID binding)
{
    FIXME("(%u, %p, %p, %p): stub\n", handle, &hba_port_wwn, &domain_port_wwn, binding);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_SetPersistentBinding(HBA_HANDLE handle, HBA_WWN hba_port_wwn,
                                            HBA_WWN domain_port_wwn, PVOID binding)
{
    FIXME("(%u, %p, %p, %p): stub\n", handle, &hba_port_wwn, &domain_port_wwn, binding);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_RemovePersistentBinding(HBA_HANDLE handle, HBA_WWN hba_port_wwn,
                                               HBA_WWN domain_port_wwn, PVOID binding)
{
    FIXME("(%u, %p, %p, %p): stub\n", handle, &hba_port_wwn, &domain_port_wwn, binding);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_RemoveAllPersistentBindings(HBA_HANDLE handle, HBA_WWN hba_port_wwn,
                                                   HBA_WWN domain_port_wwn)
{
    FIXME("(%u, %p, %p): stub\n", handle, &hba_port_wwn, &domain_port_wwn);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetPhyStatistics(HBA_HANDLE handle, HBA_UINT32 port_index,
                                        HBA_UINT32 phy_index, PVOID stats)
{
    FIXME("(%u, %u, %u, %p): stub\n", handle, port_index, phy_index, stats);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetPortAttributesByWWN(HBA_HANDLE handle, HBA_WWN port_wwn,
                                              HBA_WWN domain_port_wwn, PVOID attributes)
{
    FIXME("(%u, %p, %p, %p): stub\n", handle, &port_wwn, &domain_port_wwn, attributes);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetPortType(HBA_HANDLE handle, HBA_UINT32 port_index, HBA_UINT32 *port_type)
{
    FIXME("(%u, %u, %p): stub\n", handle, port_index, port_type);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetProtocolStatistics(HBA_HANDLE handle, HBA_UINT32 port_index,
                                             HBA_UINT32 protocol_type, PVOID stats)
{
    FIXME("(%u, %u, %u, %p): stub\n", handle, port_index, protocol_type, stats);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_GetTargetMapping(HBA_HANDLE handle, HBA_WWN hba_port_wwn,
                                        HBA_WWN domain_port_wwn, PVOID mapping)
{
    FIXME("(%u, %p, %p, %p): stub\n", handle, &hba_port_wwn, &domain_port_wwn, mapping);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_RegisterForAdapterEvents(PVOID callback, PVOID user_data,
                                                HBA_HANDLE handle, HBA_CALLBACKHANDLE *cb_handle)
{
    FIXME("(%p, %p, %u, %p): stub\n", callback, user_data, handle, cb_handle);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_RegisterForAdapterPhyStatEvents(PVOID callback, PVOID user_data,
                                                       HBA_HANDLE handle, HBA_WWN port_wwn,
                                                       HBA_UINT32 phy_index, PVOID stats,
                                                       HBA_UINT32 stat_type,
                                                       HBA_CALLBACKHANDLE *cb_handle)
{
    FIXME("(%p, %p, %u, %p, %u, %p, %u, %p): stub\n", callback, user_data, handle, &port_wwn,
          phy_index, stats, stat_type, cb_handle);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_RegisterForAdapterPortEvents(PVOID callback, PVOID user_data,
                                                    HBA_HANDLE handle, HBA_WWN port_wwn,
                                                    HBA_UINT32 specific_port_event,
                                                    HBA_CALLBACKHANDLE *cb_handle)
{
    FIXME("(%p, %p, %u, %p, %u, %p): stub\n", callback, user_data, handle, &port_wwn,
          specific_port_event, cb_handle);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_RegisterForAdapterPortStatEvents(PVOID callback, PVOID user_data,
                                                        HBA_HANDLE handle, HBA_WWN port_wwn,
                                                        HBA_UINT32 protocol_type, PVOID stats,
                                                        HBA_UINT32 stat_type,
                                                        HBA_CALLBACKHANDLE *cb_handle)
{
    FIXME("(%p, %p, %u, %p, %u, %p, %u, %p): stub\n", callback, user_data, handle, &port_wwn,
          protocol_type, stats, stat_type, cb_handle);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_RegisterForTargetEvents(PVOID callback, PVOID user_data, HBA_HANDLE handle,
                                               HBA_WWN hba_port_wwn, HBA_WWN discovered_port_wwn,
                                               HBA_WWN domain_port_wwn, HBA_UINT32 all_targets,
                                               HBA_CALLBACKHANDLE *cb_handle)
{
    FIXME("(%p, %p, %u, %p, %p, %p, %u, %p): stub\n", callback, user_data, handle, &hba_port_wwn,
          &discovered_port_wwn, &domain_port_wwn, all_targets, cb_handle);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_ScsiInquiry(HBA_HANDLE handle, HBA_WWN hba_port_wwn,
                                   HBA_WWN discovered_port_wwn, HBA_WWN domain_port_wwn,
                                   HBA_UINT64 smhba_lun, HBA_UINT8 cdb_byte1, HBA_UINT8 cdb_byte2,
                                   PVOID resp_buf, HBA_UINT32 *resp_size, HBA_UINT8 *scsi_status,
                                   PVOID sense_buf, HBA_UINT32 *sense_size)
{
    FIXME("(%u, %p, %p, %p, %s, %#x, %#x, %p, %p, %p, %p, %p): stub\n", handle, &hba_port_wwn,
          &discovered_port_wwn, &domain_port_wwn, wine_dbgstr_longlong(smhba_lun), cdb_byte1,
          cdb_byte2, resp_buf, resp_size, scsi_status, sense_buf, sense_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_ScsiReadCapacity(HBA_HANDLE handle, HBA_WWN hba_port_wwn,
                                        HBA_WWN discovered_port_wwn, HBA_WWN domain_port_wwn,
                                        HBA_UINT64 smhba_lun, PVOID resp_buf, HBA_UINT32 *resp_size,
                                        HBA_UINT8 *scsi_status, PVOID sense_buf, HBA_UINT32 *sense_size)
{
    FIXME("(%u, %p, %p, %p, %s, %p, %p, %p, %p, %p): stub\n", handle, &hba_port_wwn,
          &discovered_port_wwn, &domain_port_wwn, wine_dbgstr_longlong(smhba_lun),
          resp_buf, resp_size, scsi_status, sense_buf, sense_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_ScsiReportLuns(HBA_HANDLE handle, HBA_WWN hba_port_wwn,
                                      HBA_WWN discovered_port_wwn, HBA_WWN domain_port_wwn,
                                      PVOID resp_buf, HBA_UINT32 *resp_size, HBA_UINT8 *scsi_status,
                                      PVOID sense_buf, HBA_UINT32 *sense_size)
{
    FIXME("(%u, %p, %p, %p, %p, %p, %p, %p, %p): stub\n", handle, &hba_port_wwn,
          &discovered_port_wwn, &domain_port_wwn, resp_buf, resp_size, scsi_status,
          sense_buf, sense_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_SendECHO(HBA_HANDLE handle, HBA_WWN hba_port_wwn, HBA_WWN dest_wwn,
                                PVOID req_buf, HBA_UINT32 req_size, PVOID resp_buf,
                                HBA_UINT32 *resp_size)
{
    FIXME("(%u, %p, %p, %p, %u, %p, %p): stub\n", handle, &hba_port_wwn, &dest_wwn,
          req_buf, req_size, resp_buf, resp_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_SendSMPPassThru(HBA_HANDLE handle, HBA_WWN hba_port_wwn, HBA_WWN dest_wwn,
                                       HBA_WWN domain_port_wwn, PVOID req_buf, HBA_UINT32 req_size,
                                       PVOID resp_buf, HBA_UINT32 *resp_size)
{
    FIXME("(%u, %p, %p, %p, %p, %u, %p, %p): stub\n", handle, &hba_port_wwn, &dest_wwn,
          &domain_port_wwn, req_buf, req_size, resp_buf, resp_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}

HBA_STATUS CDECL SMHBA_SendTEST(HBA_HANDLE handle, HBA_WWN hba_port_wwn, HBA_WWN dest_wwn,
                                PVOID req_buf, HBA_UINT32 req_size)
{
    FIXME("(%u, %p, %p, %p, %u): stub\n", handle, &hba_port_wwn, &dest_wwn, req_buf, req_size);
    return HBA_STATUS_ERROR_INVALID_HANDLE;
}
