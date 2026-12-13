/*
 * EAP Peer Runtime Proxy Library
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

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(eappprxy);

typedef struct _EAP_TYPE
{
    BYTE type;
    DWORD dwVendorId;
    DWORD dwVendorType;
} EAP_TYPE;

typedef struct _EAP_METHOD_TYPE
{
    EAP_TYPE eapType;
    DWORD dwAuthorId;
} EAP_METHOD_TYPE;

C_ASSERT(sizeof(EAP_METHOD_TYPE) == 16);

static LONG init_refcount;

DWORD WINAPI EapHostPeerBeginSession(DWORD flags, EAP_METHOD_TYPE method_type,
        const void *attributes, HANDLE user_token, DWORD conn_data_size, const BYTE *conn_data,
        DWORD user_data_size, const BYTE *user_data, DWORD max_send_size, const GUID *conn_id,
        void *notify_func, void *context_data, DWORD *session_id, void **eap_error)
{
    FIXME("(%#lx, {%u,%lu,%lu,%lu}, %p, %p, %lu, %p, %lu, %p, %lu, %p, %p, %p, %p, %p) stub\n",
          flags, method_type.eapType.type, method_type.eapType.dwVendorId,
          method_type.eapType.dwVendorType, method_type.dwAuthorId, attributes, user_token,
          conn_data_size, conn_data, user_data_size, user_data, max_send_size, conn_id,
          notify_func, context_data, session_id, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!session_id) return ERROR_INVALID_PARAMETER;
    *session_id = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerClearConnection(const GUID *conn_id, void **eap_error)
{
    TRACE("(%p, %p)\n", conn_id, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!conn_id) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI EapHostPeerEndSession(DWORD session_id, void **eap_error)
{
    FIXME("(%lu, %p) stub\n", session_id, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!session_id) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

void WINAPI EapHostPeerFreeEapError(void *eap_error)
{
    TRACE("(%p)\n", eap_error);
    if (eap_error)
        HeapFree(GetProcessHeap(), 0, eap_error);
}

void WINAPI EapHostPeerFreeRuntimeMemory(BYTE *data)
{
    TRACE("(%p)\n", data);
    if (data)
        HeapFree(GetProcessHeap(), 0, data);
}

DWORD WINAPI EapHostPeerGetAuthStatus(DWORD session_id, DWORD auth_param,
        DWORD *data_size, BYTE **data, void **eap_error)
{
    FIXME("(%lu, %lu, %p, %p, %p) stub\n", session_id, auth_param, data_size, data, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!data_size || !data) return ERROR_INVALID_PARAMETER;
    *data_size = 0;
    *data = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerGetDataToUnplumbCredentials(GUID *conn_id, GUID *profile_id,
        DWORD *data_size, BYTE **data, void **eap_error)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", conn_id, profile_id, data_size, data, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!data_size || !data) return ERROR_INVALID_PARAMETER;
    *data_size = 0;
    *data = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerGetEncryptedPassword(LPCWSTR clear_password, LPWSTR *encrypted_password,
        void **eap_error)
{
    FIXME("(%p, %p, %p) stub\n", clear_password, encrypted_password, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!clear_password || !encrypted_password) return ERROR_INVALID_PARAMETER;
    *encrypted_password = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerGetIdentity(DWORD version, DWORD flags, EAP_METHOD_TYPE method_type,
        DWORD conn_data_size, const BYTE *conn_data, DWORD user_data_size, const BYTE *user_data,
        HANDLE user_token, BOOL *invoke_ui, DWORD *user_data_out_size, BYTE **user_data_out,
        LPWSTR *identity, void **eap_error, BYTE **reserved)
{
    FIXME("(%lu, %#lx, {%u,%lu,%lu,%lu}, %lu, %p, %lu, %p, %p, %p, %p, %p, %p, %p, %p) stub\n",
          version, flags, method_type.eapType.type, method_type.eapType.dwVendorId,
          method_type.eapType.dwVendorType, method_type.dwAuthorId, conn_data_size, conn_data,
          user_data_size, user_data, user_token, invoke_ui, user_data_out_size, user_data_out,
          identity, eap_error, reserved);
    if (eap_error) *eap_error = NULL;
    if (!invoke_ui || !user_data_out_size || !user_data_out || !identity)
        return ERROR_INVALID_PARAMETER;
    *invoke_ui = FALSE;
    *user_data_out_size = 0;
    *user_data_out = NULL;
    *identity = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerGetResponseAttributes(DWORD session_id, void *attributes, void **eap_error)
{
    FIXME("(%lu, %p, %p) stub\n", session_id, attributes, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!attributes) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerGetResult(DWORD session_id, DWORD reason, void *result, void **eap_error)
{
    FIXME("(%lu, %lu, %p, %p) stub\n", session_id, reason, result, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!result) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerGetSendPacket(DWORD session_id, DWORD *packet_size, BYTE **packet,
        void **eap_error)
{
    FIXME("(%lu, %p, %p, %p) stub\n", session_id, packet_size, packet, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!packet_size || !packet) return ERROR_INVALID_PARAMETER;
    *packet_size = 0;
    *packet = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerGetUIContext(DWORD session_id, DWORD *ui_context_size, BYTE **ui_context,
        void **eap_error)
{
    FIXME("(%lu, %p, %p, %p) stub\n", session_id, ui_context_size, ui_context, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!ui_context_size || !ui_context) return ERROR_INVALID_PARAMETER;
    *ui_context_size = 0;
    *ui_context = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerInitialize(void)
{
    TRACE("()\n");
    InterlockedIncrement(&init_refcount);
    return ERROR_SUCCESS;
}

DWORD WINAPI EapHostPeerProcessReceivedPacket(DWORD session_id, DWORD packet_size,
        const BYTE *packet, DWORD *action, void **eap_error)
{
    FIXME("(%lu, %lu, %p, %p, %p) stub\n", session_id, packet_size, packet, action, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!action) return ERROR_INVALID_PARAMETER;
    *action = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerSetResponseAttributes(DWORD session_id, const void *attributes,
        DWORD *action, void **eap_error)
{
    FIXME("(%lu, %p, %p, %p) stub\n", session_id, attributes, action, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!action) return ERROR_INVALID_PARAMETER;
    *action = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerSetUIContext(DWORD session_id, DWORD ui_context_size,
        const BYTE *ui_context, DWORD *action, void **eap_error)
{
    FIXME("(%lu, %lu, %p, %p, %p) stub\n", session_id, ui_context_size, ui_context, action, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!action) return ERROR_INVALID_PARAMETER;
    *action = 0;
    return ERROR_NOT_SUPPORTED;
}

void WINAPI EapHostPeerUninitialize(void)
{
    TRACE("()\n");
    if (InterlockedDecrement(&init_refcount) < 0)
        InterlockedExchange(&init_refcount, 0);
}
