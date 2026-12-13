/*
 * Virtualization-Based Security (VBS) Enclave runtime (vertdll.dll)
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

#include <stdarg.h>
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winternl.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(vertdll);

static BOOL enclave_restrict_access = FALSE;

/***********************************************************************
 *      EnclaveCopyIntoEnclave (vertdll.@)
 */
HRESULT WINAPI EnclaveCopyIntoEnclave(void *enclave_addr, const void *unsecure_addr, SIZE_T size)
{
    TRACE("(%p, %p, %Iu)\n", enclave_addr, unsecure_addr, size);

    if (!enclave_addr || !unsecure_addr)
        return E_INVALIDARG;

    if (size)
        memcpy(enclave_addr, unsecure_addr, size);
    return S_OK;
}

/***********************************************************************
 *      EnclaveCopyOutOfEnclave (vertdll.@)
 */
HRESULT WINAPI EnclaveCopyOutOfEnclave(void *unsecure_addr, const void *enclave_addr, SIZE_T size)
{
    TRACE("(%p, %p, %Iu)\n", unsecure_addr, enclave_addr, size);

    if (!unsecure_addr || !enclave_addr)
        return E_INVALIDARG;

    if (size)
        memcpy(unsecure_addr, enclave_addr, size);
    return S_OK;
}

/***********************************************************************
 *      EnclaveEncryptDataForTrustlet (vertdll.@)
 */
HRESULT WINAPI EnclaveEncryptDataForTrustlet(const void *data, UINT32 data_size,
                                             const void *trustlet_id, UINT32 *flags,
                                             void *protected_data, UINT32 buf_size,
                                             UINT32 *protected_size)
{
    FIXME("(%p, %u, %p, %p, %p, %u, %p) stub\n", data, data_size, trustlet_id, flags,
          protected_data, buf_size, protected_size);

    if (!data || !trustlet_id || !protected_size)
        return E_INVALIDARG;

    *protected_size = 0;
    return E_NOTIMPL;
}

/***********************************************************************
 *      EnclaveGetAttestationReport (vertdll.@)
 */
HRESULT WINAPI EnclaveGetAttestationReport(const UINT8 *enclave_data, void *report,
                                           UINT32 buf_size, UINT32 *output_size)
{
    FIXME("(%p, %p, %u, %p) stub\n", enclave_data, report, buf_size, output_size);

    if (!output_size)
        return E_INVALIDARG;

    *output_size = 0;
    return E_NOTIMPL;
}

/***********************************************************************
 *      EnclaveGetEnclaveInformation (vertdll.@)
 */
HRESULT WINAPI EnclaveGetEnclaveInformation(UINT32 info_size, void *enclave_info)
{
    FIXME("(%u, %p) stub\n", info_size, enclave_info);

    if (!enclave_info || !info_size)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

/***********************************************************************
 *      EnclaveRestrictContainingProcessAccess (vertdll.@)
 */
HRESULT WINAPI EnclaveRestrictContainingProcessAccess(BOOL restrict_access, BOOL *prev_restrict)
{
    TRACE("(%d, %p)\n", restrict_access, prev_restrict);

    if (prev_restrict)
        *prev_restrict = enclave_restrict_access;
    enclave_restrict_access = !!restrict_access;
    return S_OK;
}

/***********************************************************************
 *      EnclaveSealData (vertdll.@)
 */
HRESULT WINAPI EnclaveSealData(const void *data, UINT32 data_size, UINT32 identity_policy,
                               UINT32 runtime_policy, void *protected_blob, UINT32 buf_size,
                               UINT32 *protected_size)
{
    FIXME("(%p, %u, %u, %u, %p, %u, %p) stub\n", data, data_size, identity_policy,
          runtime_policy, protected_blob, buf_size, protected_size);

    if (!data || !protected_size)
        return E_INVALIDARG;

    *protected_size = 0;
    return E_NOTIMPL;
}

/***********************************************************************
 *      EnclaveUnsealData (vertdll.@)
 */
HRESULT WINAPI EnclaveUnsealData(const void *protected_blob, UINT32 blob_size,
                                 void *decrypted_data, UINT32 buf_size,
                                 UINT32 *decrypted_size, void *sealing_identity,
                                 UINT32 *unsealing_flags)
{
    FIXME("(%p, %u, %p, %u, %p, %p, %p) stub\n", protected_blob, blob_size, decrypted_data,
          buf_size, decrypted_size, sealing_identity, unsealing_flags);

    if (!protected_blob || !decrypted_size)
        return E_INVALIDARG;

    *decrypted_size = 0;
    return E_NOTIMPL;
}

/***********************************************************************
 *      EnclaveUsesAttestedKeys (vertdll.@)
 */
HRESULT WINAPI EnclaveUsesAttestedKeys(BOOL *uses_attested_keys)
{
    TRACE("(%p)\n", uses_attested_keys);

    if (!uses_attested_keys)
        return E_INVALIDARG;

    *uses_attested_keys = FALSE;
    return S_OK;
}

/***********************************************************************
 *      EnclaveVerifyAttestationReport (vertdll.@)
 */
HRESULT WINAPI EnclaveVerifyAttestationReport(UINT32 enclave_type, const void *report,
                                              UINT32 report_size)
{
    FIXME("(%u, %p, %u) stub\n", enclave_type, report, report_size);

    if (!report || !report_size)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

/***********************************************************************
 *      ExpInterlockedPopEntrySListEnd (vertdll.@)
 */
void *WINAPI ExpInterlockedPopEntrySListEnd(void)
{
    FIXME("() stub\n");
    return NULL;
}

/***********************************************************************
 *      ExpInterlockedPopEntrySListFault (vertdll.@)
 */
void *WINAPI ExpInterlockedPopEntrySListFault(void)
{
    FIXME("() stub\n");
    return NULL;
}

/***********************************************************************
 *      ExpInterlockedPopEntrySListResume (vertdll.@)
 */
void *WINAPI ExpInterlockedPopEntrySListResume(void)
{
    FIXME("() stub\n");
    return NULL;
}

/***********************************************************************
 *      GetFipsModeFromIumKernelState (vertdll.@)
 */
BOOL WINAPI GetFipsModeFromIumKernelState(BOOL *fips_mode)
{
    TRACE("(%p)\n", fips_mode);

    if (!fips_mode)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *fips_mode = FALSE;
    return TRUE;
}

/***********************************************************************
 *      GetSeedFromIumKernelState (vertdll.@)
 */
BOOL WINAPI GetSeedFromIumKernelState(void *buffer, SIZE_T size, SIZE_T *out_size)
{
    FIXME("(%p, %Iu, %p) stub\n", buffer, size, out_size);

    if (!out_size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *out_size = 0;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *      QueryFullProcess (vertdll.@)
 */
BOOL WINAPI QueryFullProcess(HANDLE process, DWORD flags, WCHAR *name, DWORD *size)
{
    FIXME("(%p, %#lx, %p, %p) stub\n", process, flags, name, size);

    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *      RtlCallEnclave (vertdll.@)
 */
NTSTATUS WINAPI RtlCallEnclave(void *routine, void *param, ULONG flags, void **return_value)
{
    FIXME("(%p, %p, %#lx, %p) stub\n", routine, param, flags, return_value);

    if (return_value)
        *return_value = NULL;
    return STATUS_NOT_SUPPORTED;
}

/***********************************************************************
 *      RtlCallEnclaveReturn (vertdll.@)
 */
NTSTATUS WINAPI RtlCallEnclaveReturn(void *return_value, ULONG flags)
{
    FIXME("(%p, %#lx) stub\n", return_value, flags);
    return STATUS_NOT_SUPPORTED;
}

/***********************************************************************
 *      RtlEnclaveCallDispatch (vertdll.@)
 */
NTSTATUS WINAPI RtlEnclaveCallDispatch(void *param, void *routine, void *arg, void **return_value)
{
    FIXME("(%p, %p, %p, %p) stub\n", param, routine, arg, return_value);
    return STATUS_NOT_SUPPORTED;
}

/***********************************************************************
 *      RtlEnclaveCallDispatchReturn (vertdll.@)
 */
NTSTATUS WINAPI RtlEnclaveCallDispatchReturn(void *return_value, NTSTATUS status)
{
    FIXME("(%p, %#lx) stub\n", return_value, status);
    return STATUS_NOT_SUPPORTED;
}

/***********************************************************************
 *      RtlReleaseResourceShared (vertdll.@)
 */
void WINAPI RtlReleaseResourceShared(RTL_RWLOCK *resource)
{
    TRACE("(%p)\n", resource);

    if (resource)
        RtlReleaseResource(resource);
}
