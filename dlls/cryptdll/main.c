/*
 * Cryptography Manager (cryptdll.dll)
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "ntsecapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(crypt);

NTSTATUS WINAPI CDBuildIntegrityVect(ULONG *count, ULONG *vect)
{
    FIXME("(%p, %p) stub\n", count, vect);
    if (count) *count = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI CDBuildVect(ULONG *count, ULONG *vect)
{
    FIXME("(%p, %p) stub\n", count, vect);
    if (count) *count = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI CDFindCommonCSystem(ULONG count, ULONG *client_types, ULONG *common_type)
{
    FIXME("(%lu, %p, %p) stub\n", count, client_types, common_type);
    if (common_type) *common_type = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI CDFindCommonCSystemWithKey(ULONG count, ULONG *client_types, ULONG key_count,
        ULONG *key_types, ULONG *common_type)
{
    FIXME("(%lu, %p, %lu, %p, %p) stub\n", count, client_types, key_count, key_types, common_type);
    if (common_type) *common_type = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI CDGenerateRandomBits(UCHAR *buffer, ULONG length)
{
    TRACE("(%p, %lu)\n", buffer, length);

    if (!buffer && length)
        return STATUS_INVALID_PARAMETER;
    if (!RtlGenRandom(buffer, length))
        return STATUS_UNSUCCESSFUL;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI CDGetIntegrityVect(ULONG *vect)
{
    FIXME("(%p) stub\n", vect);
    if (vect) *vect = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI CDLocateCSystem(ULONG type, void **csystem)
{
    FIXME("(%lu, %p) stub\n", type, csystem);
    if (csystem) *csystem = NULL;
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI CDLocateCheckSum(ULONG type, void **checksum)
{
    FIXME("(%lu, %p) stub\n", type, checksum);
    if (checksum) *checksum = NULL;
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI CDLocateRng(ULONG type, void **rng)
{
    FIXME("(%lu, %p) stub\n", type, rng);
    if (rng) *rng = NULL;
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI CDRegisterCSystem(void *csystem)
{
    FIXME("(%p) stub\n", csystem);
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI CDRegisterCheckSum(void *checksum)
{
    FIXME("(%p) stub\n", checksum);
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI CDRegisterRng(void *rng)
{
    FIXME("(%p) stub\n", rng);
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI HMACwithSHA(const UCHAR *key, ULONG key_len, const UCHAR *data, ULONG data_len,
        UCHAR *digest, ULONG digest_len)
{
    FIXME("(%p, %lu, %p, %lu, %p, %lu) stub\n", key, key_len, data, data_len, digest, digest_len);
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI KRBFXCF2(ULONG arg1, void *arg2, ULONG arg3, void *arg4, ULONG arg5,
        void *arg6, ULONG arg7, void *arg8, ULONG arg9, void *arg10, ULONG arg11)
{
    FIXME("(%lu, %p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %lu) stub\n",
            arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8, arg9, arg10, arg11);
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI PBKDF2(const UCHAR *password, ULONG password_len, const UCHAR *salt, ULONG salt_len,
        ULONG iterations, UCHAR *derived_key, ULONG derived_key_len)
{
    FIXME("(%p, %lu, %p, %lu, %lu, %p, %lu) stub\n",
            password, password_len, salt, salt_len, iterations, derived_key, derived_key_len);
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI aesCTSDecryptMsg(void *state, const UCHAR *input, ULONG input_len,
        UCHAR *output, ULONG *output_len)
{
    FIXME("(%p, %p, %lu, %p, %p) stub\n", state, input, input_len, output, output_len);
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI aesCTSEncryptMsg(void *state, const UCHAR *input, ULONG input_len,
        UCHAR *output, ULONG *output_len)
{
    FIXME("(%p, %p, %lu, %p, %p) stub\n", state, input, input_len, output, output_len);
    return STATUS_NOT_IMPLEMENTED;
}
