/*
 * Windows Firewall Base Library - IP/port/rule verification & ICF helpers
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
#include <string.h>
#include <wchar.h>
#include <wctype.h>

#include "fwbase_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(fwbase);

/* =========================================================================
 * IPv4 / IPv6 range, loopback, multicast, subnet & port helpers
 * ========================================================================= */

BOOL WINAPI Int_FwIPV4RangeContainsMulticast(const FW_IPV4_RANGE *range)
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

BOOL WINAPI Int_FwIPV6RangeContainsMulticast(const FW_IPV6_RANGE *range)
{
    if (!range)
        return FALSE;
    if (range->begin[0] == 0xff || range->end[0] == 0xff)
        return TRUE;
    return FALSE;
}

BOOL WINAPI Int_FwIsV6AddrLoopback(const BYTE *addr)
{
    static const BYTE loopback[16] = { 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,1 };

    if (!addr)
        return FALSE;
    return memcmp(addr, loopback, sizeof(loopback)) == 0;
}

HRESULT WINAPI FwIpV4SubNetDecode(const WCHAR *str, DWORD *addr, DWORD *mask)
{
    unsigned int a, b, c, d, prefix = 32;
    const WCHAR *slash;

    if (!str || !addr || !mask)
        return E_INVALIDARG;
    *addr = 0;
    *mask = 0;
    if (swscanf(str, L"%u.%u.%u.%u", &a, &b, &c, &d) != 4 ||
        a > 255 || b > 255 || c > 255 || d > 255)
        return E_INVALIDARG;
    slash = wcschr(str, '/');
    if (slash)
    {
        unsigned int m1, m2, m3, m4;
        if (swscanf(slash + 1, L"%u.%u.%u.%u", &m1, &m2, &m3, &m4) == 4 &&
            m1 <= 255 && m2 <= 255 && m3 <= 255 && m4 <= 255)
        {
            *mask = (m1 << 24) | (m2 << 16) | (m3 << 8) | m4;
        }
        else if (swscanf(slash + 1, L"%u", &prefix) == 1 && prefix <= 32)
        {
            *mask = prefix ? (~0u << (32 - prefix)) : 0;
        }
        else
        {
            return E_INVALIDARG;
        }
    }
    else
    {
        *mask = 0xffffffff;
    }
    *addr = ((a << 24) | (b << 16) | (c << 8) | d) & *mask;
    return S_OK;
}

BOOL WINAPI FwIsValidPorts(const FW_PORTS *ports)
{
    DWORD i;

    if (!ports)
        return FALSE;
    if (ports->keywords & ~FW_PORT_KEYWORD_MASK)
        return FALSE;
    if (ports->count && !ports->ranges)
        return FALSE;
    for (i = 0; i < ports->count; i++)
    {
        if (ports->ranges[i].begin > ports->ranges[i].end)
            return FALSE;
    }
    return TRUE;
}

HRESULT WINAPI FwExtractPortNumber(const WCHAR *str, WORD *port, const WCHAR **endptr)
{
    unsigned long val;
    WCHAR *end = NULL;

    if (!str || !port)
        return E_INVALIDARG;
    if (!iswdigit(*str))
        return E_INVALIDARG;
    val = wcstoul(str, &end, 10);
    if (end == str || val > 0xffff)
        return E_INVALIDARG;
    *port = (WORD)val;
    if (endptr)
        *endptr = end;
    return S_OK;
}

HRESULT WINAPI FwPortsToString(const FW_PORTS *ports, WCHAR **out_str)
{
    WCHAR *buf = NULL;
    WCHAR part[32];
    DWORD i;
    HRESULT hr;

    if (!out_str)
        return E_INVALIDARG;
    *out_str = NULL;
    if (!ports || !ports->count || !ports->ranges)
        return FwStringCopy(L"*", out_str);

    for (i = 0; i < ports->count; i++)
    {
        if (ports->ranges[i].begin == ports->ranges[i].end)
            swprintf(part, ARRAY_SIZE(part), L"%s%u", i ? L"," : L"", ports->ranges[i].begin);
        else
            swprintf(part, ARRAY_SIZE(part), L"%s%u-%u", i ? L"," : L"",
                     ports->ranges[i].begin, ports->ranges[i].end);
        if (!buf)
            hr = FwStringCopy(part, &buf);
        else
        {
            WCHAR *next = NULL;
            hr = FwStringBuild(&next, buf, part, NULL);
            if (SUCCEEDED(hr))
            {
                FwBaseFree(buf);
                buf = next;
            }
        }
        if (FAILED(hr))
        {
            FwBaseFree(buf);
            return hr;
        }
    }
    *out_str = buf;
    return S_OK;
}

BOOL WINAPI FwIsBuiltInPort(WORD port, DWORD protocol)
{
    TRACE("(%u, %lu)\n", port, protocol);
    return FALSE;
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

static int __cdecl cmp_v6_range(const void *a, const void *b)
{
    const FW_IPV6_RANGE *ra = a, *rb = b;
    int c = memcmp(ra->begin, rb->begin, 16);
    if (c)
        return c;
    return memcmp(ra->end, rb->end, 16);
}

void WINAPI FwSortAddresses(FW_ADDRESSES *addrs)
{
    if (!addrs)
        return;
    if (addrs->v4_count > 1 && addrs->v4_ranges)
        qsort(addrs->v4_ranges, addrs->v4_count, sizeof(FW_IPV4_RANGE), cmp_v4_range);
    if (addrs->v6_count > 1 && addrs->v6_ranges)
        qsort(addrs->v6_ranges, addrs->v6_count, sizeof(FW_IPV6_RANGE), cmp_v6_range);
}

static int __cdecl cmp_guid(const void *a, const void *b)
{
    return memcmp(a, b, sizeof(GUID));
}

void WINAPI FwSortInterfaceLUIDs(void *luids_struct)
{
    struct { DWORD count; GUID *items; } *s = luids_struct;
    if (!s || s->count <= 1 || !s->items)
        return;
    qsort(s->items, s->count, sizeof(GUID), cmp_guid);
}

BOOL WINAPI Isv4AddressesEmpty(const FW_ADDRESSES *addrs)
{
    if (!addrs)
        return TRUE;
    return !addrs->v4_keywords && !addrs->v4_count;
}

BOOL WINAPI Isv6AddressesEmpty(const FW_ADDRESSES *addrs)
{
    if (!addrs)
        return TRUE;
    return !addrs->v6_keywords && !addrs->v6_count;
}

BOOL WINAPI IsAddressesEmpty(const FW_ADDRESSES *addrs)
{
    return Isv4AddressesEmpty(addrs) && Isv6AddressesEmpty(addrs);
}

BOOL WINAPI IsCSRuleTunnelMode(const void *rule)
{
    FIXME("(%p) stub\n", rule);
    return FALSE;
}

BOOL WINAPI IsRuleOldAuthApp(const void *rule)
{
    FIXME("(%p) stub\n", rule);
    return FALSE;
}

BOOL WINAPI IsRuleOldGlobalOpenPort(const void *rule)
{
    FIXME("(%p) stub\n", rule);
    return FALSE;
}

BOOL WINAPI IsRuleOldv1Compliant(const void *rule)
{
    FIXME("(%p) stub\n", rule);
    return TRUE;
}

BOOL WINAPI IsRuleOpenPortOrAuthApp(const void *rule)
{
    FIXME("(%p) stub\n", rule);
    return FALSE;
}

/* =========================================================================
 * Legacy ICF, port indication & authorized app helpers
 * ========================================================================= */

void WINAPI FwAuthSuiteEmpty(void *suite)
{
    TRACE("(%p)\n", suite);
}

void WINAPI FwAuthSuiteEmptyByVersion(void *suite, WORD version)
{
    TRACE("(%p, %#x)\n", suite, version);
}

HRESULT WINAPI FwAuthorizedAppEncode(const void *app, WCHAR **encoded)
{
    FIXME("(%p, %p) stub\n", app, encoded);
    if (encoded) *encoded = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwCanonizeAuthorizedApps(void *apps, DWORD count, void *ctx)
{
    FIXME("(%p, %lu, %p) stub\n", apps, count, ctx);
    return S_OK;
}

HRESULT WINAPI FwGetAuthorizedApp(HKEY key, const WCHAR *subkey, const WCHAR *name, void *app, BOOL *found)
{
    FIXME("(%p, %s, %s, %p, %p) stub\n", key, debugstr_w(subkey), debugstr_w(name), app, found);
    if (found) *found = FALSE;
    return S_OK;
}

HRESULT WINAPI FwGetIcmpSettings(HKEY key, void *settings)
{
    FIXME("(%p, %p) stub\n", key, settings);
    return S_OK;
}

HRESULT WINAPI FwGetRemoteAdminSettings(HKEY key, void *settings)
{
    FIXME("(%p, %p) stub\n", key, settings);
    return S_OK;
}

HRESULT WINAPI FwGetService(void *service)
{
    FIXME("(%p) stub\n", service);
    return S_OK;
}

HRESULT WINAPI FwGetServiceTypes(void *types)
{
    FIXME("(%p) stub\n", types);
    return S_OK;
}

HRESULT WINAPI FwGetServices(HKEY key, void *services)
{
    FIXME("(%p, %p) stub\n", key, services);
    return S_OK;
}

HRESULT WINAPI FwGetStaticFwPort(HKEY key, const WCHAR *subkey, WORD port, DWORD proto, void *out_port)
{
    FIXME("(%p, %s, %u, %lu, %p) stub\n", key, debugstr_w(subkey), port, proto, out_port);
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

void WINAPI FwIcfAuthBypassServicesDestroy(void *services)
{
    TRACE("(%p)\n", services);
}

void WINAPI FwIcfAuthBypassSubNetsDestroy(void *subnets)
{
    TRACE("(%p)\n", subnets);
}

HRESULT WINAPI FwIcfAuthorizedAppCopy(const void *src, void *dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    return E_NOTIMPL;
}

HRESULT WINAPI FwIcfAuthorizedAppsCopy(const void *src, void *dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    return E_NOTIMPL;
}

void WINAPI FwIcfAuthorizedAppsDestroy(void *apps)
{
    TRACE("(%p)\n", apps);
}

void WINAPI FwIcfDynamicFwPortDestroy(void *port)
{
    TRACE("(%p)\n", port);
}

void WINAPI FwIcfIpV4SubNetsCanonize(void *subnets)
{
    TRACE("(%p)\n", subnets);
}

void WINAPI FwIcfIpV6SubNetsCanonize(void *subnets)
{
    TRACE("(%p)\n", subnets);
}

HRESULT WINAPI FwIcfSubNetsCopy(const void *src, void *dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    return E_NOTIMPL;
}

void WINAPI FwIcfSubNetsDestroy(void *subnets)
{
    TRACE("(%p)\n", subnets);
}

DWORD WINAPI FwIcfSubNetsGetScope(const void *subnets)
{
    TRACE("(%p)\n", subnets);
    return 0;
}

BOOL WINAPI FwIcfSubNetsIsEqual(const void *a, const void *b)
{
    TRACE("(%p, %p)\n", a, b);
    return a == b;
}

void WINAPI FwImageListDestroy(void *list)
{
    TRACE("(%p)\n", list);
}

BOOL WINAPI FwImageListHasImage(const void *list, const WCHAR *image)
{
    TRACE("(%p, %s)\n", list, debugstr_w(image));
    return FALSE;
}

HRESULT WINAPI FwStaticFwPortEncode(const void *port, WCHAR **encoded)
{
    FIXME("(%p, %p) stub\n", port, encoded);
    if (encoded) *encoded = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwStaticFwPortEncodeValueName(WORD port, DWORD proto, WCHAR **name)
{
    WCHAR buf[32];
    const WCHAR *pstr = (proto == 17) ? L"UDP" : L"TCP";

    if (!name)
        return E_INVALIDARG;
    swprintf(buf, ARRAY_SIZE(buf), L"%u:%ls", port, pstr);
    return FwStringCopy(buf, name);
}

HRESULT WINAPI FwSubNetsEncode(const void *subnets, WCHAR **encoded)
{
    FIXME("(%p, %p) stub\n", subnets, encoded);
    return FwStringCopy(L"*", encoded);
}

DWORD WINAPI FWIndicatePortInUse_Helper(const WCHAR *app, WORD port, DWORD proto, DWORD flags, DWORD reserved)
{
    FIXME("(%s, %u, %lu, %#lx, %#lx) stub\n", debugstr_w(app), port, proto, flags, reserved);
    return ERROR_SUCCESS;
}

HRESULT WINAPI FwIOReadPortUseIndications(void *key, void **data, DWORD *count)
{
    FIXME("(%p, %p, %p) stub\n", key, data, count);
    if (data) *data = NULL;
    if (count) *count = 0;
    return S_OK;
}

HRESULT WINAPI FwIOWritePortUseIndications(void *key, const void *data, DWORD count)
{
    FIXME("(%p, %p, %lu) stub\n", key, data, count);
    return S_OK;
}

/* =========================================================================
 * Rule, set, query & security descriptor verification
 * ========================================================================= */

static DWORD verify_ok(const void *obj, DWORD *status)
{
    if (status)
        *status = 0x10000; /* FW_RULE_STATUS_OK */
    return obj ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FwVerifyAuthenticationSet(const void *set, DWORD *status)
{
    return verify_ok(set, status);
}

DWORD WINAPI FwVerifyAuthenticationSetQuery(const void *query, DWORD *status)
{
    return verify_ok(query, status);
}

DWORD WINAPI FwVerifyConnectionSecurityRule(const void *rule, DWORD *status)
{
    return verify_ok(rule, status);
}

DWORD WINAPI FwVerifyConnectionSecurityRuleQuery(const void *query, DWORD *status)
{
    return verify_ok(query, status);
}

DWORD WINAPI FwVerifyCryptoSet(const void *set, DWORD *status)
{
    return verify_ok(set, status);
}

DWORD WINAPI FwVerifyCryptoSetQuery(const void *query, DWORD *status)
{
    return verify_ok(query, status);
}

DWORD WINAPI FwVerifyFirewallRule(const void *rule, DWORD *status)
{
    return verify_ok(rule, status);
}

DWORD WINAPI FwVerifyFirewallRuleQuery(const void *query, DWORD *status)
{
    return verify_ok(query, status);
}

DWORD WINAPI FwVerifyMainModeRule(const void *rule, DWORD *status)
{
    return verify_ok(rule, status);
}

DWORD WINAPI FwVerifyMainModeRuleQuery(const void *query, DWORD *status)
{
    return verify_ok(query, status);
}

DWORD WINAPI Int_FWVerifyAuthenticationSet(WORD version, const void *set, DWORD *status)
{
    return verify_ok(set, status);
}

DWORD WINAPI Int_FWVerifyConnectionSecurityRule(WORD version, const void *rule, DWORD *status)
{
    return verify_ok(rule, status);
}

DWORD WINAPI Int_FWVerifyCryptoSet(WORD version, const void *set, DWORD *status)
{
    return verify_ok(set, status);
}

DWORD WINAPI Int_FWVerifyFirewallRule(WORD version, const void *rule, DWORD *status)
{
    return verify_ok(rule, status);
}

DWORD WINAPI Int_FWVerifyHyperVRule(WORD version, const void *rule, DWORD *status)
{
    return verify_ok(rule, status);
}

DWORD WINAPI Int_FWVerifyMainModeRule(WORD version, const void *rule, DWORD *status)
{
    return verify_ok(rule, status);
}

DWORD WINAPI Int_FwValidateSecurityDescriptor(const WCHAR *sddl, DWORD *status)
{
    if (status)
        *status = 0x10000;
    return ERROR_SUCCESS;
}

DWORD WINAPI Int_FwValidateAndMigrateSecurityDescriptor(const WCHAR *sddl, WCHAR **migrated, DWORD *status)
{
    if (status)
        *status = 0x10000;
    if (migrated)
        FwStringCopy(sddl, migrated);
    return ERROR_SUCCESS;
}

DWORD WINAPI Int_FwValidateComplianceAndReduceAuthSetToVersion(const void *set, DWORD *status, WORD version)
{
    return verify_ok(set, status);
}

DWORD WINAPI Int_FwValidateComplianceAndReduceConnSecRuleToVersion(const void *rule, DWORD *status, WORD version)
{
    return verify_ok(rule, status);
}

DWORD WINAPI Int_FwValidateComplianceAndReduceCryptoSetToVersion(const void *set, DWORD *status, WORD version)
{
    return verify_ok(set, status);
}

DWORD WINAPI Int_FwValidateComplianceAndReduceFirewallRuleToVersion(const void *rule, DWORD *status, WORD version)
{
    return verify_ok(rule, status);
}

DWORD WINAPI Int_FwValidateComplianceAndReduceHyperVRuleToVersion(const void *rule, DWORD *status, WORD version, DWORD flags)
{
    return verify_ok(rule, status);
}

DWORD WINAPI Int_FwValidateComplianceAndReduceMainModeRuleToVersion(const void *rule, DWORD *status, WORD version)
{
    return verify_ok(rule, status);
}
