/*
 * EAP Peer Configuration Library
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

WINE_DEFAULT_DEBUG_CHANNEL(eappcfg);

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

typedef struct _EAP_METHOD_INFO_ARRAY
{
    DWORD dwNumberOfMethods;
    void *pEapMethods;
} EAP_METHOD_INFO_ARRAY;

C_ASSERT(sizeof(EAP_METHOD_TYPE) == 16);

DWORD WINAPI EapHostPeerConfigBlob2Xml(DWORD flags, EAP_METHOD_TYPE method_type,
        DWORD config_in_size, BYTE *config_in, void **config_doc, void **eap_error)
{
    FIXME("(%#lx, {%u,%lu,%lu,%lu}, %lu, %p, %p, %p) stub\n", flags,
          method_type.eapType.type, method_type.eapType.dwVendorId,
          method_type.eapType.dwVendorType, method_type.dwAuthorId,
          config_in_size, config_in, config_doc, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!config_doc) return ERROR_INVALID_PARAMETER;
    *config_doc = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerConfigXml2Blob(DWORD flags, void *config_doc,
        DWORD *config_out_size, BYTE **config_out, EAP_METHOD_TYPE *method_type, void **eap_error)
{
    FIXME("(%#lx, %p, %p, %p, %p, %p) stub\n", flags, config_doc,
          config_out_size, config_out, method_type, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!config_doc || !config_out_size || !config_out || !method_type)
        return ERROR_INVALID_PARAMETER;
    *config_out_size = 0;
    *config_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerCreateMethodConfiguration(DWORD flags, EAP_METHOD_TYPE method_type,
        DWORD *config_out_size, BYTE **config_out, void **eap_error)
{
    FIXME("(%#lx, {%u,%lu,%lu,%lu}, %p, %p, %p) stub\n", flags,
          method_type.eapType.type, method_type.eapType.dwVendorId,
          method_type.eapType.dwVendorType, method_type.dwAuthorId,
          config_out_size, config_out, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!config_out_size || !config_out) return ERROR_INVALID_PARAMETER;
    *config_out_size = 0;
    *config_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerCredentialsXml2Blob(DWORD flags, void *cred_doc,
        DWORD config_in_size, BYTE *config_in, DWORD *cred_out_size, BYTE **cred_out,
        EAP_METHOD_TYPE *method_type, void **eap_error)
{
    FIXME("(%#lx, %p, %lu, %p, %p, %p, %p, %p) stub\n", flags, cred_doc,
          config_in_size, config_in, cred_out_size, cred_out, method_type, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!cred_doc || !cred_out_size || !cred_out || !method_type)
        return ERROR_INVALID_PARAMETER;
    *cred_out_size = 0;
    *cred_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

void WINAPI EapHostPeerFreeErrorMemory(void *eap_error)
{
    TRACE("(%p)\n", eap_error);
    if (eap_error)
        HeapFree(GetProcessHeap(), 0, eap_error);
}

void WINAPI EapHostPeerFreeMemory(BYTE *data)
{
    TRACE("(%p)\n", data);
    if (data)
        HeapFree(GetProcessHeap(), 0, data);
}

DWORD WINAPI EapHostPeerGetMethodProperties(DWORD version, DWORD flags, EAP_METHOD_TYPE method_type,
        HANDLE user_token, DWORD conn_data_size, const BYTE *conn_data, DWORD user_data_size,
        const BYTE *user_data, void *method_prop_array, void **eap_error)
{
    FIXME("(%lu, %#lx, {%u,%lu,%lu,%lu}, %p, %lu, %p, %lu, %p, %p, %p) stub\n",
          version, flags, method_type.eapType.type, method_type.eapType.dwVendorId,
          method_type.eapType.dwVendorType, method_type.dwAuthorId,
          user_token, conn_data_size, conn_data, user_data_size, user_data,
          method_prop_array, eap_error);
    if (eap_error) *eap_error = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerGetMethods(EAP_METHOD_INFO_ARRAY *method_info_array, void **eap_error)
{
    TRACE("(%p, %p)\n", method_info_array, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!method_info_array) return ERROR_INVALID_PARAMETER;
    method_info_array->dwNumberOfMethods = 0;
    method_info_array->pEapMethods = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI EapHostPeerInvokeConfigUI(HWND hwnd_parent, DWORD flags, EAP_METHOD_TYPE method_type,
        DWORD config_in_size, const BYTE *config_in, DWORD *config_out_size, BYTE **config_out,
        void **eap_error)
{
    FIXME("(%p, %#lx, {%u,%lu,%lu,%lu}, %lu, %p, %p, %p, %p) stub\n", hwnd_parent, flags,
          method_type.eapType.type, method_type.eapType.dwVendorId,
          method_type.eapType.dwVendorType, method_type.dwAuthorId,
          config_in_size, config_in, config_out_size, config_out, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!config_out_size || !config_out) return ERROR_INVALID_PARAMETER;
    *config_out_size = 0;
    *config_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerInvokeIdentityUI(DWORD version, EAP_METHOD_TYPE method_type, DWORD flags,
        HWND hwnd_parent, DWORD conn_data_size, const BYTE *conn_data, DWORD user_data_size,
        const BYTE *user_data, DWORD *user_data_out_size, BYTE **user_data_out,
        LPWSTR *identity, void **eap_error, void **reserved)
{
    FIXME("(%lu, {%u,%lu,%lu,%lu}, %#lx, %p, %lu, %p, %lu, %p, %p, %p, %p, %p, %p) stub\n",
          version, method_type.eapType.type, method_type.eapType.dwVendorId,
          method_type.eapType.dwVendorType, method_type.dwAuthorId, flags, hwnd_parent,
          conn_data_size, conn_data, user_data_size, user_data, user_data_out_size,
          user_data_out, identity, eap_error, reserved);
    if (eap_error) *eap_error = NULL;
    if (!user_data_out_size || !user_data_out || !identity) return ERROR_INVALID_PARAMETER;
    *user_data_out_size = 0;
    *user_data_out = NULL;
    *identity = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerInvokeInteractiveUI(HWND hwnd_parent, DWORD ui_context_size,
        const BYTE *ui_context, DWORD *data_out_size, BYTE **data_out, void **eap_error)
{
    FIXME("(%p, %lu, %p, %p, %p, %p) stub\n", hwnd_parent, ui_context_size,
          ui_context, data_out_size, data_out, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!data_out_size || !data_out) return ERROR_INVALID_PARAMETER;
    *data_out_size = 0;
    *data_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerQueryCredentialInputFields(HANDLE user_token, EAP_METHOD_TYPE method_type,
        DWORD flags, DWORD config_in_size, const BYTE *config_in, void *cred_fields,
        void **eap_error)
{
    FIXME("(%p, {%u,%lu,%lu,%lu}, %#lx, %lu, %p, %p, %p) stub\n", user_token,
          method_type.eapType.type, method_type.eapType.dwVendorId,
          method_type.eapType.dwVendorType, method_type.dwAuthorId,
          flags, config_in_size, config_in, cred_fields, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!cred_fields) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerQueryInteractiveUIInputFields(DWORD version, DWORD flags,
        DWORD ui_context_size, const BYTE *ui_context, void *interactive_fields,
        void **eap_error, void **reserved)
{
    FIXME("(%lu, %#lx, %lu, %p, %p, %p, %p) stub\n", version, flags, ui_context_size,
          ui_context, interactive_fields, eap_error, reserved);
    if (eap_error) *eap_error = NULL;
    if (!interactive_fields) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerQueryUIBlobFromInteractiveUIInputFields(DWORD version, DWORD flags,
        DWORD ui_context_size, const BYTE *ui_context, const void *interactive_data,
        DWORD *ui_blob_size, BYTE **ui_blob, void **eap_error, void **reserved)
{
    FIXME("(%lu, %#lx, %lu, %p, %p, %p, %p, %p, %p) stub\n", version, flags, ui_context_size,
          ui_context, interactive_data, ui_blob_size, ui_blob, eap_error, reserved);
    if (eap_error) *eap_error = NULL;
    if (!ui_blob_size || !ui_blob) return ERROR_INVALID_PARAMETER;
    *ui_blob_size = 0;
    *ui_blob = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EapHostPeerQueryUserBlobFromCredentialInputFields(HANDLE user_token,
        EAP_METHOD_TYPE method_type, DWORD flags, DWORD config_in_size, const BYTE *config_in,
        const void *cred_data, DWORD *user_blob_size, BYTE **user_blob, void **eap_error)
{
    FIXME("(%p, {%u,%lu,%lu,%lu}, %#lx, %lu, %p, %p, %p, %p, %p) stub\n", user_token,
          method_type.eapType.type, method_type.eapType.dwVendorId,
          method_type.eapType.dwVendorType, method_type.dwAuthorId,
          flags, config_in_size, config_in, cred_data, user_blob_size, user_blob, eap_error);
    if (eap_error) *eap_error = NULL;
    if (!user_blob_size || !user_blob) return ERROR_INVALID_PARAMETER;
    *user_blob_size = 0;
    *user_blob = NULL;
    return ERROR_NOT_SUPPORTED;
}
