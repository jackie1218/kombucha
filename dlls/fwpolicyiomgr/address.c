/*
 * Windows Firewall Policy IO Manager - address, port & token helpers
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

#include <stdlib.h>

#include "fwpolicyiomgr_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(fwpolicyiomgr);

BOOL WINAPI FwIPV4RangeContainsMulticast(const FW_IPV4_RANGE *range)
{
    if (!range)
        return FALSE;
    if ((range->begin & 0xf0000000) == 0xe0000000)
        return TRUE;
    if ((range->end & 0xf0000000) == 0xe0000000)
        return TRUE;
    if (range->begin <= 0xe0000000 && range->end >= 0xe0000000)
        return TRUE;
    return FALSE;
}

BOOL WINAPI FwIPV6RangeContainsMulticast(const FW_IPV6_RANGE *range)
{
    if (!range)
        return FALSE;
    return range->begin[0] == 0xff || range->end[0] == 0xff;
}

BOOL WINAPI FwIsV6AddrLoopback(const BYTE *addr)
{
    static const BYTE loopback[16] = { 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,1 };

    if (!addr)
        return FALSE;
    return memcmp(addr, loopback, sizeof(loopback)) == 0;
}

HRESULT WINAPI FwPolioConvertIPv6SubNetToRange(const FW_IPV6_SUBNET *subnet, FW_IPV6_RANGE *range)
{
    DWORD full_bytes, rem_bits, i;

    if (!subnet || !range || subnet->prefix_len > 128)
        return E_INVALIDARG;

    full_bytes = subnet->prefix_len / 8;
    rem_bits = subnet->prefix_len % 8;

    for (i = 0; i < 16; i++)
    {
        if (i < full_bytes)
        {
            range->begin[i] = subnet->addr[i];
            range->end[i] = subnet->addr[i];
        }
        else if (i == full_bytes && rem_bits)
        {
            BYTE mask = (BYTE)(0xff << (8 - rem_bits));
            range->begin[i] = subnet->addr[i] & mask;
            range->end[i] = subnet->addr[i] | (BYTE)(~mask);
        }
        else
        {
            range->begin[i] = 0x00;
            range->end[i] = 0xff;
        }
    }
    return S_OK;
}

HRESULT WINAPI FwConvertIPv6SubNetToRange(const FW_IPV6_SUBNET *subnet, FW_IPV6_RANGE *range)
{
    return FwPolioConvertIPv6SubNetToRange(subnet, range);
}

void WINAPI FwPolioEmptyWFAddresses(FW_ADDRESSES *addrs)
{
    if (!addrs)
        return;
    polio_free(addrs->v4_ranges);
    polio_free(addrs->v6_ranges);
    memset(addrs, 0, sizeof(*addrs));
}

HRESULT WINAPI FwPolioCopyWFAddressesContents(const FW_ADDRESSES *src, FW_ADDRESSES *dst)
{
    if (!src || !dst)
        return E_INVALIDARG;
    memset(dst, 0, sizeof(*dst));
    dst->v4_keywords = src->v4_keywords;
    dst->v6_keywords = src->v6_keywords;

    if (src->v4_count && src->v4_ranges)
    {
        dst->v4_ranges = polio_alloc(src->v4_count * sizeof(FW_IPV4_RANGE));
        if (!dst->v4_ranges)
            return E_OUTOFMEMORY;
        memcpy(dst->v4_ranges, src->v4_ranges, src->v4_count * sizeof(FW_IPV4_RANGE));
        dst->v4_count = src->v4_count;
    }
    if (src->v6_count && src->v6_ranges)
    {
        dst->v6_ranges = polio_alloc(src->v6_count * sizeof(FW_IPV6_RANGE));
        if (!dst->v6_ranges)
        {
            FwPolioEmptyWFAddresses(dst);
            return E_OUTOFMEMORY;
        }
        memcpy(dst->v6_ranges, src->v6_ranges, src->v6_count * sizeof(FW_IPV6_RANGE));
        dst->v6_count = src->v6_count;
    }
    return S_OK;
}

static int __cdecl cmp_v4_range(const void *a, const void *b)
{
    const FW_IPV4_RANGE *ra = a, *rb = b;
    if (ra->begin != rb->begin)
        return (ra->begin < rb->begin) ? -1 : 1;
    if (ra->end != rb->end)
        return (ra->end < rb->end) ? -1 : 1;
    return 0;
}

HRESULT WINAPI FwPolioMergeAddresses(FW_ADDRESSES *addrs)
{
    DWORD i, out;

    if (!addrs)
        return E_INVALIDARG;
    if (addrs->v4_count > 1 && addrs->v4_ranges)
    {
        qsort(addrs->v4_ranges, addrs->v4_count, sizeof(FW_IPV4_RANGE), cmp_v4_range);
        out = 0;
        for (i = 1; i < addrs->v4_count; i++)
        {
            if (addrs->v4_ranges[i].begin <= addrs->v4_ranges[out].end ||
                (addrs->v4_ranges[out].end != 0xffffffff &&
                 addrs->v4_ranges[i].begin == addrs->v4_ranges[out].end + 1))
            {
                if (addrs->v4_ranges[i].end > addrs->v4_ranges[out].end)
                    addrs->v4_ranges[out].end = addrs->v4_ranges[i].end;
            }
            else
            {
                addrs->v4_ranges[++out] = addrs->v4_ranges[i];
            }
        }
        addrs->v4_count = out + 1;
    }
    return S_OK;
}

HRESULT WINAPI FwRemoveDuplicateAddresses(FW_ADDRESSES *addrs)
{
    return FwPolioMergeAddresses(addrs);
}

HRESULT WINAPI FwUniteWFAddressesContents(const FW_ADDRESSES *a, const FW_ADDRESSES *b, FW_ADDRESSES *out)
{
    if (!out)
        return E_INVALIDARG;
    memset(out, 0, sizeof(*out));
    if (!a && !b)
        return S_OK;
    if (!a)
        return FwPolioCopyWFAddressesContents(b, out);
    if (!b)
        return FwPolioCopyWFAddressesContents(a, out);

    out->v4_keywords = a->v4_keywords | b->v4_keywords;
    out->v6_keywords = a->v6_keywords | b->v6_keywords;
    if (a->v4_count + b->v4_count)
    {
        out->v4_ranges = polio_alloc((a->v4_count + b->v4_count) * sizeof(FW_IPV4_RANGE));
        if (!out->v4_ranges)
            return E_OUTOFMEMORY;
        if (a->v4_count && a->v4_ranges)
            memcpy(out->v4_ranges, a->v4_ranges, a->v4_count * sizeof(FW_IPV4_RANGE));
        if (b->v4_count && b->v4_ranges)
            memcpy(out->v4_ranges + a->v4_count, b->v4_ranges, b->v4_count * sizeof(FW_IPV4_RANGE));
        out->v4_count = a->v4_count + b->v4_count;
    }
    if (a->v6_count + b->v6_count)
    {
        out->v6_ranges = polio_alloc((a->v6_count + b->v6_count) * sizeof(FW_IPV6_RANGE));
        if (!out->v6_ranges)
        {
            FwPolioEmptyWFAddresses(out);
            return E_OUTOFMEMORY;
        }
        if (a->v6_count && a->v6_ranges)
            memcpy(out->v6_ranges, a->v6_ranges, a->v6_count * sizeof(FW_IPV6_RANGE));
        if (b->v6_count && b->v6_ranges)
            memcpy(out->v6_ranges + a->v6_count, b->v6_ranges, b->v6_count * sizeof(FW_IPV6_RANGE));
        out->v6_count = a->v6_count + b->v6_count;
    }
    return FwPolioMergeAddresses(out);
}

HRESULT WINAPI FwSubtractAddresses(const FW_ADDRESSES *a, const FW_ADDRESSES *b, FW_ADDRESSES *out)
{
    FIXME("(%p, %p, %p) stub\n", a, b, out);
    if (!out)
        return E_INVALIDARG;
    return a ? FwPolioCopyWFAddressesContents(a, out) : S_OK;
}

HRESULT WINAPI FwInvertAddresses(const FW_ADDRESSES *src, FW_ADDRESSES *dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (!dst)
        return E_INVALIDARG;
    memset(dst, 0, sizeof(*dst));
    return S_OK;
}

HRESULT WINAPI FwNegateAddresses(FW_ADDRESSES *addrs)
{
    FIXME("(%p) stub\n", addrs);
    return addrs ? S_OK : E_INVALIDARG;
}

BOOL WINAPI FwAreAllContainedInAddresses(const FW_ADDRESSES *sub, const FW_ADDRESSES *sup)
{
    FIXME("(%p, %p) stub\n", sub, sup);
    return sub == sup;
}

BOOL WINAPI IsEqualAddresses(const FW_ADDRESSES *a, const FW_ADDRESSES *b)
{
    if (a == b)
        return TRUE;
    if (!a || !b)
        return FALSE;
    if (a->v4_keywords != b->v4_keywords || a->v6_keywords != b->v6_keywords ||
        a->v4_count != b->v4_count || a->v6_count != b->v6_count)
        return FALSE;
    if (a->v4_count && memcmp(a->v4_ranges, b->v4_ranges, a->v4_count * sizeof(FW_IPV4_RANGE)))
        return FALSE;
    if (a->v6_count && memcmp(a->v6_ranges, b->v6_ranges, a->v6_count * sizeof(FW_IPV6_RANGE)))
        return FALSE;
    return TRUE;
}

BOOL WINAPI IsEqualFwPorts(const FW_PORTS *a, const FW_PORTS *b)
{
    if (a == b)
        return TRUE;
    if (!a || !b)
        return FALSE;
    if (a->keywords != b->keywords || a->count != b->count)
        return FALSE;
    if (a->count && memcmp(a->ranges, b->ranges, a->count * sizeof(FW_PORT_RANGE)))
        return FALSE;
    return TRUE;
}

BOOL WINAPI IsPortsEmpty(const FW_PORTS *ports)
{
    if (!ports)
        return TRUE;
    return !ports->keywords && !ports->count;
}

BOOL WINAPI IsUnicastExplicitAddressesEmpty(const FW_ADDRESSES *addrs)
{
    if (!addrs)
        return TRUE;
    return !addrs->v4_count && !addrs->v6_count;
}

BOOL WINAPI Isv4Orv6AddressesEmpty(const FW_ADDRESSES *addrs, BOOL is_v6)
{
    if (!addrs)
        return TRUE;
    return is_v6 ? (!addrs->v6_keywords && !addrs->v6_count)
                 : (!addrs->v4_keywords && !addrs->v4_count);
}

SIZE_T WINAPI CalculateOpenPortOrAuthAppAddrStringSize(const FW_ADDRESSES *addrs)
{
    TRACE("(%p)\n", addrs);
    return 2; /* "*" + NUL */
}

SIZE_T WINAPI CalculateOpenPortOrAuthAppAddrStringSize2(const FW_ADDRESSES *addrs, DWORD flags)
{
    TRACE("(%p, %#lx)\n", addrs, flags);
    return 2;
}

DWORD WINAPI GetOpenPortOrAuthAppAddrScope(const FW_ADDRESSES *addrs)
{
    TRACE("(%p)\n", addrs);
    if (!addrs || (!addrs->v4_count && !addrs->v6_count && !addrs->v4_keywords && !addrs->v6_keywords))
        return 0; /* NET_FW_SCOPE_ALL */
    return 2; /* NET_FW_SCOPE_CUSTOM */
}

HRESULT WINAPI GetOpenPortorAuthAppAddrAsString(const FW_ADDRESSES *addrs, DWORD flags, WCHAR **out_str)
{
    if (!out_str)
        return E_INVALIDARG;
    *out_str = polio_strdup(L"*");
    return *out_str ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI GetOpenPortorAuthAppAsBSTR(const FW_ADDRESSES *addrs, BSTR *out_bstr)
{
    if (!out_bstr)
        return E_INVALIDARG;
    *out_bstr = SysAllocString(L"*");
    return *out_bstr ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI OpenPortOrAuthAppAddrToString(const FW_ADDRESSES *addrs, DWORD flags, WCHAR **out_str)
{
    return GetOpenPortorAuthAppAddrAsString(addrs, flags, out_str);
}

HRESULT WINAPI OpenPortOrAuthAppAddrToStringInt2(const FW_ADDRESSES *addrs, DWORD flags, WCHAR *buf,
                                                 SIZE_T buf_len, SIZE_T *out_len)
{
    if (out_len) *out_len = 2;
    if (!buf || buf_len < 2)
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    wcscpy(buf, L"*");
    return S_OK;
}

HRESULT WINAPI OpenPortOrAuthAppAddrToStringInt3(const FW_ADDRESSES *addrs, DWORD flags, DWORD f2,
                                                 DWORD f3, WCHAR *buf, SIZE_T buf_len,
                                                 SIZE_T *out_len, void *reserved)
{
    return OpenPortOrAuthAppAddrToStringInt2(addrs, flags, buf, buf_len, out_len);
}

HRESULT WINAPI StringToOpenPortOrAuthAppAddress(const WCHAR *str, FW_ADDRESSES *addrs)
{
    if (!addrs)
        return E_INVALIDARG;
    memset(addrs, 0, sizeof(*addrs));
    if (!str || !*str || !wcscmp(str, L"*"))
        return S_OK;
    return S_OK;
}

HRESULT WINAPI StringToOpenPortOrAuthAppAddress2(const WCHAR *str, DWORD flags, FW_ADDRESSES *addrs)
{
    return StringToOpenPortOrAuthAppAddress(str, addrs);
}

HRESULT WINAPI StringArrayToOpenPortOrAuthAppAddress(DWORD count, const WCHAR *const *strs,
                                                     DWORD flags, FW_ADDRESSES *addrs)
{
    if (!addrs)
        return E_INVALIDARG;
    memset(addrs, 0, sizeof(*addrs));
    return S_OK;
}

HRESULT WINAPI ValidatePortOrAppAddressString(const WCHAR *str)
{
    return str ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwParseAddressToken(const WCHAR *token, FW_ADDRESSES *addrs)
{
    FIXME("(%s, %p) stub\n", debugstr_w(token), addrs);
    return addrs ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwParseAllPortVersions(const WCHAR *str, FW_PORTS *ports)
{
    FIXME("(%s, %p) stub\n", debugstr_w(str), ports);
    if (!ports)
        return E_INVALIDARG;
    memset(ports, 0, sizeof(*ports));
    return S_OK;
}

HRESULT WINAPI FwParseICMPTypeCodes(const WCHAR *str, void *icmp)
{
    FIXME("(%s, %p) stub\n", debugstr_w(str), icmp);
    return icmp ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwParseInterfaceType(const WCHAR *str, DWORD *types)
{
    if (!types)
        return E_INVALIDARG;
    *types = 0;
    if (!str || !*str || !_wcsicmp(str, L"All"))
        *types = 0x7;
    else
    {
        if (wcsstr(str, L"Wireless")) *types |= 1;
        if (wcsstr(str, L"Lan") || wcsstr(str, L"LAN")) *types |= 2;
        if (wcsstr(str, L"RemoteAccess")) *types |= 4;
    }
    return S_OK;
}

HRESULT WINAPI FwParseInterfaceTypeCsp(const WCHAR *str, DWORD *types)
{
    return FwParseInterfaceType(str, types);
}

HRESULT WINAPI FwICFProfileToWfProfile(DWORD icf_profile, DWORD *wf_profile)
{
    if (!wf_profile)
        return E_INVALIDARG;
    switch (icf_profile)
    {
    case 0: *wf_profile = 1; break; /* DOMAIN */
    case 1: *wf_profile = 2; break; /* PRIVATE */
    case 2: *wf_profile = 4; break; /* PUBLIC */
    default: *wf_profile = 0x7fffffff; break;
    }
    return S_OK;
}

HRESULT WINAPI FwICFProtocolToWfProtocol(DWORD icf_proto, WORD *wf_proto)
{
    if (!wf_proto)
        return E_INVALIDARG;
    switch (icf_proto)
    {
    case 6:   *wf_proto = 6; break;   /* TCP */
    case 17:  *wf_proto = 17; break;  /* UDP */
    default:  *wf_proto = 256; break; /* ANY */
    }
    return S_OK;
}

HRESULT WINAPI FwWfProtocolToICFProtocol(WORD wf_proto, DWORD *icf_proto)
{
    if (!icf_proto)
        return E_INVALIDARG;
    switch (wf_proto)
    {
    case 6:   *icf_proto = 6; break;
    case 17:  *icf_proto = 17; break;
    default:  *icf_proto = 256; break;
    }
    return S_OK;
}
