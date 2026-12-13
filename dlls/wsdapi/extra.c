/*
 * Web Services on Devices API extra entry points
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
#include <wchar.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "wsdbase.h"
#include "wsddisco.h"
#include "wsdxml.h"
#include "wsdutil.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wsdapi);

HRESULT WINAPI WSDAddFirewallCheck(void *a1, void *a2)
{
    FIXME("(%p, %p): stub\n", a1, a2);
    return S_OK;
}

HRESULT WINAPI WSDRemoveFirewallCheck(void *a1)
{
    FIXME("(%p): stub\n", a1);
    return S_OK;
}

HRESULT WINAPI WSDNotifyNetworkChange(void *callback, void *context, HANDLE *handle)
{
    FIXME("(%p, %p, %p): stub\n", callback, context, handle);
    if (handle) *handle = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDCancelNetworkChangeNotify(HANDLE handle)
{
    FIXME("(%p): stub\n", handle);
    return S_OK;
}

BOOL WINAPI WSDXMLCompareNames(const WSDXML_NAME *name1, const WSDXML_NAME *name2)
{
    TRACE("(%p, %p)\n", name1, name2);

    if (name1 == name2) return TRUE;
    if (!name1 || !name2) return FALSE;
    if (!name1->LocalName || !name2->LocalName) return FALSE;
    if (wcscmp(name1->LocalName, name2->LocalName) != 0) return FALSE;
    if (name1->Space && name2->Space)
    {
        if (name1->Space->Uri && name2->Space->Uri)
            return wcscmp(name1->Space->Uri, name2->Space->Uri) == 0;
        return name1->Space->Uri == name2->Space->Uri;
    }
    return name1->Space == name2->Space;
}

HRESULT WINAPI WSDCopyNameList(WSD_NAME_LIST *src, WSD_NAME_LIST **dst)
{
    FIXME("(%p, %p): stub\n", src, dst);
    if (!dst) return E_INVALIDARG;
    *dst = NULL;
    if (!src) return S_OK;
    return E_NOTIMPL;
}

BOOL WINAPI WSDCompareEndpoints(const void *ep1, const void *ep2)
{
    FIXME("(%p, %p): stub\n", ep1, ep2);
    return ep1 == ep2;
}

HRESULT WINAPI WSDCopyEndpoint(const void *src, void **dst)
{
    FIXME("(%p, %p): stub\n", src, dst);
    if (!dst) return E_INVALIDARG;
    *dst = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDCreateDeviceHost(const WCHAR *local_id, IWSDXMLContext *context, void **device_host)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_w(local_id), context, device_host);
    if (!device_host) return E_INVALIDARG;
    *device_host = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDCreateDeviceHost2(const WCHAR *local_id, IWSDXMLContext *context,
        void *config_params, DWORD config_param_count, void **device_host)
{
    FIXME("(%s, %p, %p, %lu, %p): stub\n", debugstr_w(local_id), context, config_params, config_param_count, device_host);
    if (!device_host) return E_INVALIDARG;
    *device_host = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDCreateDeviceHostAdvanced(const WCHAR *local_id, IWSDXMLContext *context,
        void **host_addresses, DWORD host_address_count, void **device_host)
{
    FIXME("(%s, %p, %p, %lu, %p): stub\n", debugstr_w(local_id), context, host_addresses, host_address_count, device_host);
    if (!device_host) return E_INVALIDARG;
    *device_host = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDCreateDeviceProxy(const WCHAR *device_id, const WCHAR *local_id,
        IWSDXMLContext *context, void **device_proxy)
{
    FIXME("(%s, %s, %p, %p): stub\n", debugstr_w(device_id), debugstr_w(local_id), context, device_proxy);
    if (!device_proxy) return E_INVALIDARG;
    *device_proxy = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDCreateDeviceProxy2(const WCHAR *device_id, const WCHAR *local_id,
        IWSDXMLContext *context, void *config_params, DWORD config_param_count, void **device_proxy)
{
    FIXME("(%s, %s, %p, %p, %lu, %p): stub\n", debugstr_w(device_id), debugstr_w(local_id),
          context, config_params, config_param_count, device_proxy);
    if (!device_proxy) return E_INVALIDARG;
    *device_proxy = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDCreateDeviceProxyAdvanced(const WCHAR *device_id, IWSDAddress *device_address,
        const WCHAR *local_id, IWSDXMLContext *context, void **device_proxy)
{
    FIXME("(%s, %p, %s, %p, %p): stub\n", debugstr_w(device_id), device_address,
          debugstr_w(local_id), context, device_proxy);
    if (!device_proxy) return E_INVALIDARG;
    *device_proxy = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDCreateDiscoveryProvider2(IWSDXMLContext *context, void *config_params,
        DWORD config_param_count, IWSDiscoveryProvider **provider)
{
    TRACE("(%p, %p, %lu, %p)\n", context, config_params, config_param_count, provider);
    return WSDCreateDiscoveryProvider(context, provider);
}

HRESULT WINAPI WSDCreateDiscoveryPublisher2(IWSDXMLContext *context, void *config_params,
        DWORD config_param_count, IWSDiscoveryPublisher **publisher)
{
    TRACE("(%p, %p, %lu, %p)\n", context, config_params, config_param_count, publisher);
    return WSDCreateDiscoveryPublisher(context, publisher);
}

HRESULT WINAPI WSDCreateHttpAddress(void **address)
{
    FIXME("(%p): stub\n", address);
    if (!address) return E_INVALIDARG;
    *address = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDCreateHttpMessageParameters(void **tx_params)
{
    FIXME("(%p): stub\n", tx_params);
    if (!tx_params) return E_INVALIDARG;
    *tx_params = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDCreateHttpTransport(const WCHAR *address, void *config, void **transport)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_w(address), config, transport);
    if (!transport) return E_INVALIDARG;
    *transport = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDCreateMetadataAgent(const WCHAR *device_id, const WCHAR *local_id,
        IWSDXMLContext *context, void *config, void **agent)
{
    FIXME("(%s, %s, %p, %p, %p): stub\n", debugstr_w(device_id), debugstr_w(local_id), context, config, agent);
    if (!agent) return E_INVALIDARG;
    *agent = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDCreateOutboundAttachment(void **attachment)
{
    FIXME("(%p): stub\n", attachment);
    if (!attachment) return E_INVALIDARG;
    *attachment = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDCreateUdpTransport(void **transport)
{
    FIXME("(%p): stub\n", transport);
    if (!transport) return E_INVALIDARG;
    *transport = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDGenerateFault(const WCHAR *code, const WCHAR *subcode, const WCHAR *reason,
        const WCHAR *detail, IWSDXMLContext *context, void **fault)
{
    FIXME("(%s, %s, %s, %s, %p, %p): stub\n", debugstr_w(code), debugstr_w(subcode),
          debugstr_w(reason), debugstr_w(detail), context, fault);
    if (!fault) return E_INVALIDARG;
    *fault = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDGenerateFaultEx(WSDXML_NAME *code, WSDXML_NAME *subcode, void *reasons,
        const WCHAR *detail, void **fault)
{
    FIXME("(%p, %p, %p, %s, %p): stub\n", code, subcode, reasons, debugstr_w(detail), fault);
    if (!fault) return E_INVALIDARG;
    *fault = NULL;
    return E_NOTIMPL;
}

DWORD WINAPI WSDGenerateRandomDelay(DWORD min_delay, DWORD max_delay)
{
    TRACE("(%lu, %lu)\n", min_delay, max_delay);
    if (max_delay <= min_delay)
        return min_delay;
    return min_delay + (GetTickCount() % (max_delay - min_delay + 1));
}

HRESULT WINAPI WSDGetConfigurationOption(DWORD option, void *out_buf, DWORD out_buf_size)
{
    FIXME("(%lu, %p, %lu): stub\n", option, out_buf, out_buf_size);
    if (!out_buf) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDSetConfigurationOption(DWORD option, const void *in_buf, DWORD in_buf_size)
{
    FIXME("(%lu, %p, %lu): stub\n", option, in_buf, in_buf_size);
    if (!in_buf) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDProcessFault(const void *fault, IWSDXMLContext *context, HRESULT *hr_out)
{
    FIXME("(%p, %p, %p): stub\n", fault, context, hr_out);
    if (hr_out) *hr_out = E_FAIL;
    return E_NOTIMPL;
}

HRESULT WINAPI WSDUriDecode(const WCHAR *source, DWORD cch_source, WCHAR **dest_out, DWORD *cch_dest_out)
{
    WCHAR *buf;
    DWORD len;

    TRACE("(%s, %lu, %p, %p)\n", debugstr_wn(source, cch_source), cch_source, dest_out, cch_dest_out);

    if (!source || !dest_out)
        return E_INVALIDARG;

    len = cch_source;
    buf = WSDAllocateLinkedMemory(NULL, (len + 1) * sizeof(WCHAR));
    if (!buf) return E_OUTOFMEMORY;
    if (len) memcpy(buf, source, len * sizeof(WCHAR));
    buf[len] = 0;
    *dest_out = buf;
    if (cch_dest_out) *cch_dest_out = len;
    return S_OK;
}

HRESULT WINAPI WSDUriEncode(const WCHAR *source, DWORD cch_source, WCHAR **dest_out, DWORD *cch_dest_out)
{
    WCHAR *buf;
    DWORD len;

    TRACE("(%s, %lu, %p, %p)\n", debugstr_wn(source, cch_source), cch_source, dest_out, cch_dest_out);

    if (!source || !dest_out)
        return E_INVALIDARG;

    len = cch_source;
    buf = WSDAllocateLinkedMemory(NULL, (len + 1) * sizeof(WCHAR));
    if (!buf) return E_OUTOFMEMORY;
    if (len) memcpy(buf, source, len * sizeof(WCHAR));
    buf[len] = 0;
    *dest_out = buf;
    if (cch_dest_out) *cch_dest_out = len;
    return S_OK;
}

HRESULT WINAPI WSDXMLGetNameFromBuiltinNamespace(const WCHAR *ns, const WCHAR *name, WSDXML_NAME **out_name)
{
    FIXME("(%s, %s, %p): stub\n", debugstr_w(ns), debugstr_w(name), out_name);
    if (!out_name) return E_INVALIDARG;
    *out_name = NULL;
    return E_NOTIMPL;
}
