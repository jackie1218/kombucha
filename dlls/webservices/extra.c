/*
 * Web Services extra entry points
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
#include "webservices.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(webservices);

static BOOL is_xml_whitespace(WCHAR ch)
{
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
}

HRESULT WINAPI WsAbandonCall(void *proxy, ULONG call_id, WS_ERROR *error)
{
    FIXME("(%p, %lu, %p): stub\n", proxy, call_id, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsAbandonMessage(WS_CHANNEL *channel, WS_MESSAGE *message, WS_ERROR *error)
{
    FIXME("(%p, %p, %p): stub\n", channel, message, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsAbortListener(WS_LISTENER *listener, WS_ERROR *error)
{
    FIXME("(%p, %p): stub\n", listener, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsAbortServiceHost(void *host, WS_ERROR *error)
{
    FIXME("(%p, %p): stub\n", host, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsAsyncExecute(void *async_state, void *operation, ULONG callback_model,
        void *callback_state, const WS_ASYNC_CONTEXT *async_context, WS_ERROR *error)
{
    FIXME("(%p, %p, %lu, %p, %p, %p): stub\n", async_state, operation, callback_model,
          callback_state, async_context, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsCheckMustUnderstandHeaders(WS_MESSAGE *message, WS_ERROR *error)
{
    FIXME("(%p, %p): stub\n", message, error);
    if (!message)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WsCloseServiceHost(void *host, const WS_ASYNC_CONTEXT *async_context, WS_ERROR *error)
{
    FIXME("(%p, %p, %p): stub\n", host, async_context, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsCombineUrl(const WS_STRING *base_url, const WS_STRING *reference_url,
        ULONG flags, WS_HEAP *heap, WS_STRING *result_url, WS_ERROR *error)
{
    FIXME("(%p, %p, %#lx, %p, %p, %p): stub\n", base_url, reference_url, flags, heap, result_url, error);
    if (!base_url || !reference_url || !heap || !result_url)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI WsCopyError(WS_ERROR *source, WS_ERROR *target)
{
    FIXME("(%p, %p): stub\n", source, target);
    if (!source || !target)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI WsCreateFaultFromError(WS_ERROR *error, HRESULT fault_error_code,
        ULONG disclosure, WS_HEAP *heap, void *fault)
{
    FIXME("(%p, %#lx, %lu, %p, %p): stub\n", error, fault_error_code, disclosure, heap, fault);
    if (!error || !heap || !fault)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI WsCreateMetadata(const void *properties, ULONG property_count,
        void **metadata, WS_ERROR *error)
{
    FIXME("(%p, %lu, %p, %p): stub\n", properties, property_count, metadata, error);
    if (!metadata)
        return E_INVALIDARG;
    *metadata = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WsCreateServiceEndpointFromTemplate(WS_CHANNEL_TYPE channel_type,
        const void *properties, ULONG property_count, const WS_STRING *template_name,
        const void *service_contract, void *authorization_callback, WS_HEAP *heap,
        void *template_properties, ULONG template_property_count, const void *template_value,
        ULONG template_value_size, void **service_endpoint, WS_ERROR *error, void *extra)
{
    FIXME("(%u, %p, %lu, %p, %p, %p, %p, %p, %lu, %p, %lu, %p, %p, %p): stub\n",
          channel_type, properties, property_count, template_name, service_contract,
          authorization_callback, heap, template_properties, template_property_count,
          template_value, template_value_size, service_endpoint, error, extra);
    if (service_endpoint) *service_endpoint = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WsCreateServiceHost(const void **endpoints, USHORT endpoint_count,
        const void *properties, ULONG property_count, void **host, WS_ERROR *error)
{
    FIXME("(%p, %u, %p, %lu, %p, %p): stub\n", endpoints, endpoint_count, properties, property_count, host, error);
    if (!host)
        return E_INVALIDARG;
    *host = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WsCreateXmlSecurityToken(WS_XML_BUFFER *token_xml, void *proof_key,
        const void *properties, ULONG property_count, void **token, WS_ERROR *error)
{
    FIXME("(%p, %p, %p, %lu, %p, %p): stub\n", token_xml, proof_key, properties, property_count, token, error);
    if (!token)
        return E_INVALIDARG;
    *token = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WsEndReaderCanonicalization(WS_XML_READER *reader, WS_ERROR *error)
{
    FIXME("(%p, %p): stub\n", reader, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsEndWriterCanonicalization(WS_XML_WRITER *writer, WS_ERROR *error)
{
    FIXME("(%p, %p): stub\n", writer, error);
    return E_NOTIMPL;
}

void WINAPI WsFreeMetadata(void *metadata)
{
    TRACE("(%p)\n", metadata);
}

void WINAPI WsFreeSecurityToken(void *token)
{
    TRACE("(%p)\n", token);
}

void WINAPI WsFreeServiceHost(void *host)
{
    TRACE("(%p)\n", host);
}

HRESULT WINAPI WsGetHeaderAttributes(WS_MESSAGE *message, WS_XML_READER *reader,
        ULONG *header_attributes, WS_ERROR *error)
{
    FIXME("(%p, %p, %p, %p): stub\n", message, reader, header_attributes, error);
    if (header_attributes) *header_attributes = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI WsGetMetadataEndpoints(void *metadata, void *endpoints, WS_ERROR *error)
{
    FIXME("(%p, %p, %p): stub\n", metadata, endpoints, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsGetMetadataProperty(void *metadata, ULONG id, void *value,
        ULONG value_size, WS_ERROR *error)
{
    FIXME("(%p, %lu, %p, %lu, %p): stub\n", metadata, id, value, value_size, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsGetMissingMetadataDocumentAddress(void *metadata, void **address, WS_ERROR *error)
{
    FIXME("(%p, %p, %p): stub\n", metadata, address, error);
    if (address) *address = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WsGetOperationContextProperty(const void *context, ULONG id, void *value,
        ULONG value_size, WS_ERROR *error)
{
    FIXME("(%p, %lu, %p, %lu, %p): stub\n", context, id, value, value_size, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsGetPolicyAlternativeCount(void *policy, ULONG *count, WS_ERROR *error)
{
    FIXME("(%p, %p, %p): stub\n", policy, count, error);
    if (count) *count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI WsGetPolicyProperty(void *policy, ULONG id, void *value,
        ULONG value_size, WS_ERROR *error)
{
    FIXME("(%p, %lu, %p, %lu, %p): stub\n", policy, id, value, value_size, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsGetSecurityContextProperty(void *context, ULONG id, void *value,
        ULONG value_size, WS_ERROR *error)
{
    FIXME("(%p, %lu, %p, %lu, %p): stub\n", context, id, value, value_size, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsGetSecurityTokenProperty(void *token, ULONG id, void *value,
        ULONG value_size, WS_HEAP *heap, WS_ERROR *error)
{
    FIXME("(%p, %lu, %p, %lu, %p, %p): stub\n", token, id, value, value_size, heap, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsGetServiceHostProperty(void *host, ULONG id, void *value,
        ULONG value_size, WS_ERROR *error)
{
    FIXME("(%p, %lu, %p, %lu, %p): stub\n", host, id, value, value_size, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsMarkHeaderAsUnderstood(WS_MESSAGE *message, const WS_XML_NODE_POSITION *header_pos,
        WS_ERROR *error)
{
    FIXME("(%p, %p, %p): stub\n", message, header_pos, error);
    if (!message || !header_pos)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WsMatchPolicyAlternative(void *policy, ULONG alternative_index,
        void *policy_constraints, BOOL match_required, WS_HEAP *heap, WS_ERROR *error)
{
    FIXME("(%p, %lu, %p, %d, %p, %p): stub\n", policy, alternative_index,
          policy_constraints, match_required, heap, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsOpenServiceHost(void *host, const WS_ASYNC_CONTEXT *async_context, WS_ERROR *error)
{
    FIXME("(%p, %p, %p): stub\n", host, async_context, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsPullBytes(WS_XML_WRITER *writer, void *callback, void *callback_state, WS_ERROR *error)
{
    FIXME("(%p, %p, %p, %p): stub\n", writer, callback, callback_state, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsPushBytes(WS_XML_READER *reader, void *callback, void *callback_state, WS_ERROR *error)
{
    FIXME("(%p, %p, %p, %p): stub\n", reader, callback, callback_state, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsReadArray(WS_XML_READER *reader, const WS_XML_STRING *local_name,
        const WS_XML_STRING *ns, WS_VALUE_TYPE value_type, void *array, ULONG array_size,
        ULONG item_offset, ULONG item_count, ULONG *actual_item_count, WS_ERROR *error)
{
    FIXME("(%p, %p, %p, %u, %p, %lu, %lu, %lu, %p, %p): stub\n", reader, local_name, ns,
          value_type, array, array_size, item_offset, item_count, actual_item_count, error);
    if (actual_item_count) *actual_item_count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI WsReadEndpointAddressExtension(WS_XML_READER *reader, WS_ENDPOINT_ADDRESS *endpoint_addr,
        ULONG extension_type, WS_READ_OPTION read_option, WS_HEAP *heap, void *value,
        ULONG value_size, WS_ERROR *error)
{
    FIXME("(%p, %p, %lu, %u, %p, %p, %lu, %p): stub\n", reader, endpoint_addr, extension_type,
          read_option, heap, value, value_size, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsReadMetadata(void *metadata, WS_XML_READER *reader,
        const WS_STRING *url, WS_ERROR *error)
{
    FIXME("(%p, %p, %p, %p): stub\n", metadata, reader, url, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsReadXmlBufferFromBytes(WS_XML_READER *reader, const WS_XML_DICTIONARY *dictionary,
        const void *properties, ULONG property_count, const void *bytes, ULONG byte_count,
        WS_HEAP *heap, WS_XML_BUFFER **xml_buffer, WS_ERROR *error)
{
    FIXME("(%p, %p, %p, %lu, %p, %lu, %p, %p, %p): stub\n", reader, dictionary, properties,
          property_count, bytes, byte_count, heap, xml_buffer, error);
    if (xml_buffer) *xml_buffer = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WsRegisterOperationForCancel(const void *context, void *cancel_callback,
        void *freestate_callback, void *user_state, WS_ERROR *error)
{
    FIXME("(%p, %p, %p, %p, %p): stub\n", context, cancel_callback, freestate_callback, user_state, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsRemoveNode(const WS_XML_NODE_POSITION *node_position, WS_ERROR *error)
{
    FIXME("(%p, %p): stub\n", node_position, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsRequestSecurityToken(WS_CHANNEL *channel, const void *properties,
        ULONG property_count, void **token, const WS_ASYNC_CONTEXT *async_context, WS_ERROR *error)
{
    FIXME("(%p, %p, %lu, %p, %p, %p): stub\n", channel, properties, property_count, token, async_context, error);
    if (token) *token = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WsResetMetadata(void *metadata, WS_ERROR *error)
{
    FIXME("(%p, %p): stub\n", metadata, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsResetServiceHost(void *host, WS_ERROR *error)
{
    FIXME("(%p, %p): stub\n", host, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsRevokeSecurityContext(void *context, WS_ERROR *error)
{
    FIXME("(%p, %p): stub\n", context, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsSendFaultMessageForError(WS_CHANNEL *channel, WS_MESSAGE *reply_message,
        WS_ERROR *fault_error, HRESULT fault_error_code, ULONG disclosure,
        WS_MESSAGE *request_message, const WS_ASYNC_CONTEXT *async_context, WS_ERROR *error)
{
    FIXME("(%p, %p, %p, %#lx, %lu, %p, %p, %p): stub\n", channel, reply_message, fault_error,
          fault_error_code, disclosure, request_message, async_context, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsSetFaultErrorDetail(WS_ERROR *error, const WS_FAULT_DETAIL_DESCRIPTION *desc,
        WS_WRITE_OPTION write_option, const void *value, ULONG value_size)
{
    FIXME("(%p, %p, %u, %p, %lu): stub\n", error, desc, write_option, value, value_size);
    return E_NOTIMPL;
}

HRESULT WINAPI WsStartReaderCanonicalization(WS_XML_READER *reader, void *write_callback,
        void *write_callback_state, const void *properties, ULONG property_count, WS_ERROR *error)
{
    FIXME("(%p, %p, %p, %p, %lu, %p): stub\n", reader, write_callback, write_callback_state,
          properties, property_count, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsStartWriterCanonicalization(WS_XML_WRITER *writer, void *write_callback,
        void *write_callback_state, const void *properties, ULONG property_count, WS_ERROR *error)
{
    FIXME("(%p, %p, %p, %p, %lu, %p): stub\n", writer, write_callback, write_callback_state,
          properties, property_count, error);
    return E_NOTIMPL;
}

HRESULT WINAPI WsTrimXmlWhitespace(const WCHAR *chars, ULONG char_count,
        const WCHAR **trimmed_chars, ULONG *trimmed_count, WS_ERROR *error)
{
    ULONG start = 0, end = char_count;

    TRACE("(%p, %lu, %p, %p, %p)\n", chars, char_count, trimmed_chars, trimmed_count, error);

    if ((!chars && char_count) || !trimmed_chars || !trimmed_count)
        return E_INVALIDARG;

    while (start < end && is_xml_whitespace(chars[start]))
        start++;
    while (end > start && is_xml_whitespace(chars[end - 1]))
        end--;

    *trimmed_chars = chars ? chars + start : NULL;
    *trimmed_count = end - start;
    return S_OK;
}

HRESULT WINAPI WsVerifyXmlNCName(const WCHAR *chars, ULONG char_count, WS_ERROR *error)
{
    ULONG i;

    TRACE("(%p, %lu, %p)\n", chars, char_count, error);

    if (!chars || !char_count)
        return WS_E_INVALID_FORMAT;

    if (chars[0] == ':' || (chars[0] >= '0' && chars[0] <= '9') || chars[0] == '-' || chars[0] == '.' || is_xml_whitespace(chars[0]))
        return WS_E_INVALID_FORMAT;

    for (i = 0; i < char_count; i++)
    {
        if (chars[i] == ':' || chars[i] == '<' || chars[i] == '>' || chars[i] == '&' || is_xml_whitespace(chars[i]))
            return WS_E_INVALID_FORMAT;
    }

    return S_OK;
}
