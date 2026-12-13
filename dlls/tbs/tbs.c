/*
 * Trusted Platform Module Base Services
 *
 * Copyright 2021 Alex Henrie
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

#include "windef.h"
#include "tbs.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(tbs);

TBS_RESULT WINAPI Tbsi_Context_Create(const TBS_CONTEXT_PARAMS *params, TBS_HCONTEXT *out)
{
    FIXME("(%p, %p) stub\n", params, out);
    return TBS_E_TPM_NOT_FOUND;
}

TBS_RESULT WINAPI Tbsi_GetDeviceInfo(UINT32 size, void *info)
{
    FIXME("(%u, %p) stub\n", size, info);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI GetDeviceIDString(WCHAR *out, UINT32 size, UINT32 *used, BOOL *tpm)
{
    FIXME("(%p, %u, %p, %p) stub\n", out, size, used, tpm);
    return E_NOTIMPL;
}

HRESULT WINAPI GetDeviceID(BYTE *out, UINT32 size, UINT32 *used, BOOL *tpm)
{
    FIXME("(%p, %u, %p, %p) stub\n", out, size, used, tpm);
    if (used) *used = 0;
    if (tpm) *tpm = FALSE;
    return E_NOTIMPL;
}

HRESULT WINAPI GetDeviceIDWithTimeout(BYTE *out, UINT32 size, UINT32 *used, BOOL *tpm, DWORD timeout)
{
    FIXME("(%p, %u, %p, %p, %lu) stub\n", out, size, used, tpm, timeout);
    if (used) *used = 0;
    if (tpm) *tpm = FALSE;
    return E_NOTIMPL;
}

BOOL WINAPI Tbsi_Is_Tpm_Present(void)
{
    TRACE("()\n");
    return FALSE;
}

TBS_RESULT WINAPI Tbsi_Create_Windows_Key(UINT32 key_handle)
{
    FIXME("(%#x) stub\n", key_handle);
    return TBS_E_TPM_NOT_FOUND;
}

TBS_RESULT WINAPI Tbsi_Create_Attestation_From_Log(const BYTE *log, UINT32 log_size,
        const BYTE *pcr_mask, UINT32 pcr_mask_size, const BYTE *nonce, UINT32 nonce_size,
        BYTE *out, UINT32 *out_size, UINT32 flags)
{
    FIXME("(%p, %u, %p, %u, %p, %u, %p, %p, %#x) stub\n",
          log, log_size, pcr_mask, pcr_mask_size, nonce, nonce_size, out, out_size, flags);
    if (out_size) *out_size = 0;
    return TBS_E_TPM_NOT_FOUND;
}

TBS_RESULT WINAPI Tbsi_FilterLog(const BYTE *log, UINT32 log_size, const BYTE *filter,
        UINT32 filter_size, BYTE *out, UINT32 *out_size)
{
    FIXME("(%p, %u, %p, %u, %p, %p) stub\n", log, log_size, filter, filter_size, out, out_size);
    if (out_size) *out_size = 0;
    return TBS_E_TPM_NOT_FOUND;
}

TBS_RESULT WINAPI Tbsi_Get_OwnerAuth(TBS_HCONTEXT context, UINT32 owner_auth_type,
        BYTE *out, UINT32 *out_size)
{
    FIXME("(%p, %u, %p, %p) stub\n", context, owner_auth_type, out, out_size);
    if (out_size) *out_size = 0;
    return TBS_E_TPM_NOT_FOUND;
}

TBS_RESULT WINAPI Tbsi_Get_TCG_Log(TBS_HCONTEXT context, BYTE *out, UINT32 *out_size)
{
    FIXME("(%p, %p, %p) stub\n", context, out, out_size);
    if (out_size) *out_size = 0;
    return TBS_E_TPM_NOT_FOUND;
}

TBS_RESULT WINAPI Tbsi_Get_TCG_Log_Ex(UINT32 log_type, BYTE *out, UINT32 *out_size)
{
    FIXME("(%u, %p, %p) stub\n", log_type, out, out_size);
    if (out_size) *out_size = 0;
    return TBS_E_TPM_NOT_FOUND;
}

TBS_RESULT WINAPI Tbsi_Get_TCG_Logs(UINT32 first_log, UINT32 *log_count, BYTE *out,
        UINT32 *out_size, UINT32 *flags, UINT32 *reserved)
{
    FIXME("(%u, %p, %p, %p, %p, %p) stub\n", first_log, log_count, out, out_size, flags, reserved);
    if (log_count) *log_count = 0;
    if (out_size) *out_size = 0;
    return TBS_E_TPM_NOT_FOUND;
}

TBS_RESULT WINAPI Tbsi_Physical_Presence_Command(TBS_HCONTEXT context, const BYTE *input,
        UINT32 input_size, BYTE *output, UINT32 *output_size)
{
    FIXME("(%p, %p, %u, %p, %p) stub\n", context, input, input_size, output, output_size);
    if (output_size) *output_size = 0;
    return TBS_E_TPM_NOT_FOUND;
}

TBS_RESULT WINAPI Tbsi_Revoke_Attestation(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

TBS_RESULT WINAPI Tbsi_ShaHash(TBS_HCONTEXT context, UINT32 alg, const BYTE *data, UINT32 data_size,
        BYTE *out, UINT32 out_size, UINT32 *out_len, void *reserved)
{
    FIXME("(%p, %u, %p, %u, %p, %u, %p, %p) stub\n", context, alg, data, data_size, out, out_size, out_len, reserved);
    if (out_len) *out_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

TBS_RESULT WINAPI Tbsi_Tpm_Vendor_Maintenance_Mode(UINT32 flags, void *params)
{
    FIXME("(%#x, %p) stub\n", flags, params);
    return TBS_E_TPM_NOT_FOUND;
}

TBS_RESULT WINAPI Tbsip_Cancel_Commands(TBS_HCONTEXT context)
{
    FIXME("(%p) stub\n", context);
    return TBS_E_INVALID_CONTEXT;
}

TBS_RESULT WINAPI Tbsip_Context_Close(TBS_HCONTEXT context)
{
    FIXME("(%p) stub\n", context);
    return 0;
}

TBS_RESULT WINAPI Tbsip_Submit_Command(TBS_HCONTEXT context, UINT32 locality, UINT32 priority,
        const BYTE *command, UINT32 command_size, BYTE *result, UINT32 *result_size)
{
    FIXME("(%p, %u, %u, %p, %u, %p, %p) stub\n",
          context, locality, priority, command, command_size, result, result_size);
    if (result_size) *result_size = 0;
    return TBS_E_INVALID_CONTEXT;
}

TBS_RESULT WINAPI Tbsip_Submit_Command_NonBlocking(TBS_HCONTEXT context, UINT32 locality, UINT32 priority,
        const BYTE *command, UINT32 command_size, BYTE *result, UINT32 *result_size)
{
    FIXME("(%p, %u, %u, %p, %u, %p, %p) stub\n",
          context, locality, priority, command, command_size, result, result_size);
    if (result_size) *result_size = 0;
    return TBS_E_INVALID_CONTEXT;
}

TBS_RESULT WINAPI Tbsip_TestInterruptInformation(void *info)
{
    FIXME("(%p) stub\n", info);
    return TBS_E_TPM_NOT_FOUND;
}

TBS_RESULT WINAPI Tbsip_TestMorBit(void *info)
{
    FIXME("(%p) stub\n", info);
    return TBS_E_TPM_NOT_FOUND;
}
