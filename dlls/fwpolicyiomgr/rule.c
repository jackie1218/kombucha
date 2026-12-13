/*
 * Windows Firewall Policy IO Manager - rule, set & object serialization helpers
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

#include "fwpolicyiomgr_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(fwpolicyiomgr);

/* =========================================================================
 * Free / Empty helpers
 * ========================================================================= */

void WINAPI FwAuthSetFree(void *set)
{
    polio_free(set);
}

void WINAPI FwCryptoSetFree(void *set)
{
    polio_free(set);
}

void WINAPI FwFreeWFRule(void *rule)
{
    polio_free(rule);
}

void WINAPI FwEmptyWFRule(void *rule)
{
    TRACE("(%p)\n", rule);
}

void WINAPI FwCSRuleEmpty(void *rule)
{
    TRACE("(%p)\n", rule);
}

void WINAPI FwCSRuleEmptyByBinaryVersion(void *rule, WORD version)
{
    TRACE("(%p, %#x)\n", rule, version);
}

void WINAPI FwCSRuleFree(void *rule)
{
    polio_free(rule);
}

void WINAPI FwMMRuleFree(void *rule)
{
    polio_free(rule);
}

void WINAPI FwDownlevelAuthSetFree(void *set, WORD version)
{
    polio_free(set);
}

void WINAPI FwDownlevelFirewallRuleEmpty(void *rule, WORD version)
{
    TRACE("(%p, %#x)\n", rule, version);
}

void WINAPI FwAppContainerChangeFree(void *change)
{
    polio_free(change);
}

void WINAPI FwBinariesFree(DWORD count, WCHAR **binaries)
{
    DWORD i;

    if (!binaries)
        return;
    for (i = 0; i < count; i++)
        polio_free(binaries[i]);
    polio_free(binaries);
}

void WINAPI FwChkBuildSidAndAttributesFree(DWORD count, void *sids)
{
    polio_free(sids);
}

void WINAPI FwCleanupPhase1Sa(void *sa)
{
    TRACE("(%p)\n", sa);
}

void WINAPI FwFreeDynamicKeywordAddressDataBySchemaVersion(void *data, WORD version)
{
    polio_free(data);
}

void WINAPI FwFreeDynamicKeywordAddressesInternal(void *data)
{
    polio_free(data);
}

void WINAPI FwFreeHyperVPortsBySchemaVersion(void *ports, WORD version)
{
    polio_free(ports);
}

void WINAPI FwFreeHyperVRulesBySchemaVersion(void *rules, WORD version)
{
    polio_free(rules);
}

void WINAPI FwFreeHyperVVMCreatorsBySchemaVersion(void *creators, WORD version)
{
    polio_free(creators);
}

void WINAPI FwFreeObjects(void *objs, DWORD type)
{
    polio_free(objs);
}

void WINAPI FwFreeRules(void *rules, DWORD type)
{
    polio_free(rules);
}

void WINAPI FwFreeSets(void *sets, DWORD type)
{
    polio_free(sets);
}

void WINAPI FwDoNothingOnObject(void *obj)
{
    TRACE("(%p)\n", obj);
}

void WINAPI FreeAbsoluteInterfaces(void *ifaces)
{
    polio_free(ifaces);
}

HRESULT WINAPI MakeAbsoluteInterfaces(const void *src, void **dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (dst) *dst = NULL;
    return S_OK;
}

/* =========================================================================
 * Copy / Default creation helpers
 * ========================================================================= */

HRESULT WINAPI CopyIcmpSettings(void *ctx)
{
    FIXME("(%p) stub\n", ctx);
    return S_OK;
}

HRESULT WINAPI CopyIcmpV4Rules(void *ctx)
{
    FIXME("(%p) stub\n", ctx);
    return S_OK;
}

HRESULT WINAPI CopyIcmpV6Rules(void *ctx)
{
    FIXME("(%p) stub\n", ctx);
    return S_OK;
}

HRESULT WINAPI CreateDefaultAuthAppRule(void *app, DWORD profiles, void **out_rule)
{
    FIXME("(%p, %#lx, %p) stub\n", app, profiles, out_rule);
    if (out_rule) *out_rule = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateDefaultIcmpRule(DWORD profiles, void **out_rule)
{
    FIXME("(%#lx, %p) stub\n", profiles, out_rule);
    if (out_rule) *out_rule = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateDefaultOpenPortRule(DWORD profiles, void **out_rule)
{
    FIXME("(%#lx, %p) stub\n", profiles, out_rule);
    if (out_rule) *out_rule = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateDefaultPerInterfaceIcmpRule(DWORD profiles, void **out_rule)
{
    FIXME("(%#lx, %p) stub\n", profiles, out_rule);
    if (out_rule) *out_rule = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateDefaultPerInterfaceOpenPortRule(DWORD profiles, void **out_rule)
{
    FIXME("(%#lx, %p) stub\n", profiles, out_rule);
    if (out_rule) *out_rule = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateDefaultRemoteAdminRule(DWORD a1, DWORD a2, DWORD a3, DWORD a4,
                                            DWORD a5, DWORD a6, void **out_rule)
{
    FIXME("(%#lx, %#lx, %#lx, %#lx, %#lx, %#lx, %p) stub\n", a1, a2, a3, a4, a5, a6, out_rule);
    if (out_rule) *out_rule = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateDefaultRule(DWORD profiles, void **out_rule)
{
    FIXME("(%#lx, %p) stub\n", profiles, out_rule);
    if (out_rule) *out_rule = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwCopyLUID(const GUID *src, GUID *dst)
{
    if (!src || !dst)
        return E_INVALIDARG;
    *dst = *src;
    return S_OK;
}

HRESULT WINAPI FwCopyPortRange(const FW_PORT_RANGE *src, FW_PORT_RANGE *dst)
{
    if (!src || !dst)
        return E_INVALIDARG;
    *dst = *src;
    return S_OK;
}

HRESULT WINAPI FwCopyPortsContents(const FW_PORTS *src, FW_PORTS *dst)
{
    if (!src || !dst)
        return E_INVALIDARG;
    memset(dst, 0, sizeof(*dst));
    dst->keywords = src->keywords;
    if (src->count && src->ranges)
    {
        dst->ranges = polio_alloc(src->count * sizeof(FW_PORT_RANGE));
        if (!dst->ranges)
            return E_OUTOFMEMORY;
        memcpy(dst->ranges, src->ranges, src->count * sizeof(FW_PORT_RANGE));
        dst->count = src->count;
    }
    return S_OK;
}

HRESULT WINAPI FwCopyPlatform(const void *src, void *dst)
{
    if (!src || !dst)
        return E_INVALIDARG;
    memcpy(dst, src, sizeof(DWORD));
    return S_OK;
}

HRESULT WINAPI FwCopyICMPTypeCode(const void *src, void *dst)
{
    if (!src || !dst)
        return E_INVALIDARG;
    memcpy(dst, src, sizeof(DWORD));
    return S_OK;
}

HRESULT WINAPI FwCopyInterfaceIndexes(const void *src, void *dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    return (src && dst) ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwCopyInterfaceLuids(const void *src, void *dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    return (src && dst) ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwPolioCopyAuthSet(const void *src, void **dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (dst) *dst = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwCopyAuthSetListToLowerVersion(WORD ver, const void *src, void **dst, DWORD flags)
{
    FIXME("(%#x, %p, %p, %#lx) stub\n", ver, src, dst, flags);
    if (dst) *dst = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwCopyAuthSetToLowerVersion(WORD ver, const void *src, void **dst)
{
    FIXME("(%#x, %p, %p) stub\n", ver, src, dst);
    if (dst) *dst = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwCopyAuthsetToHigherVersion(WORD ver, const void *src, void **dst)
{
    FIXME("(%#x, %p, %p) stub\n", ver, src, dst);
    if (dst) *dst = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwCopyCSRule(const void *src, void **dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (dst) *dst = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwCopyCryptoSet(const void *src, void **dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (dst) *dst = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwCopyHyperVPort(const void *src, void **dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (dst) *dst = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwCopyHyperVRule(const void *src, void **dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (dst) *dst = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwCopyHyperVVMCreator(const void *src, void **dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (dst) *dst = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwCopyMMRule(const void *src, void **dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (dst) *dst = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwCopyRule(const void *src, void **dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (dst) *dst = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwConvertFwRuleToHyperVRule(const void *fw_rule, void **hv_rule)
{
    FIXME("(%p, %p) stub\n", fw_rule, hv_rule);
    if (hv_rule) *hv_rule = NULL;
    return E_NOTIMPL;
}

/* =========================================================================
 * Verification, comparison, encoding & SID helpers
 * ========================================================================= */

HRESULT WINAPI FwAdvPolicyDecodeFirewallRule(const WCHAR *encoded, void **rule)
{
    FIXME("(%s, %p) stub\n", debugstr_w(encoded), rule);
    if (rule) *rule = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwAdvPolicyEncodeRule(const void *rule, WCHAR **encoded)
{
    FIXME("(%p, %p) stub\n", rule, encoded);
    if (encoded) *encoded = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwAdvPolicyVerifyFirewallRule(const void *rule)
{
    return rule ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwCSRuleVerify(const void *rule)
{
    return rule ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwMMRuleVerify(const void *rule)
{
    return rule ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwHyperVRuleVerify(const void *rule)
{
    return rule ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwVerifyWFRuleSemantics(const void *rule)
{
    return rule ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwSddlStringVerify(const WCHAR *sddl)
{
    return sddl ? S_OK : E_INVALIDARG;
}

int WINAPI FwCompareCSRule(const void *a, const void *b)
{
    if (a == b) return 0;
    return (a < b) ? -1 : 1;
}

int WINAPI FwCompareFWRule(const void *a, const void *b)
{
    if (a == b) return 0;
    return (a < b) ? -1 : 1;
}

BOOL WINAPI IsFwRuleHyperVApplicable(const void *rule)
{
    return FALSE;
}

BOOL WINAPI IsRuleLegacyICMPSettings(const void *rule)
{
    return FALSE;
}

BOOL WINAPI IsRulePerInterfaceIcmp(const void *rule)
{
    return FALSE;
}

BOOL WINAPI IsRulePerInterfaceOpenPort(const void *rule)
{
    return FALSE;
}

HRESULT WINAPI FwEncodeSyntacticallyImportantFields(const void *rule, DWORD flags, WCHAR **out)
{
    FIXME("(%p, %#lx, %p) stub\n", rule, flags, out);
    if (out) *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwEncodeSyntacticallyImportantFieldsInt(const void *rule, WCHAR **out)
{
    FIXME("(%p, %p) stub\n", rule, out);
    if (out) *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwReduceHyperVRulesToVersion(void *rules, WORD version)
{
    TRACE("(%p, %#x)\n", rules, version);
    return S_OK;
}

HRESULT WINAPI FwReduceObjectsToVersion(DWORD type, WORD version, void *objs, DWORD count,
                                        DWORD flags, void *reserved)
{
    TRACE("(%lu, %#x, %p, %lu, %#lx, %p)\n", type, version, objs, count, flags, reserved);
    return S_OK;
}

HRESULT WINAPI FwSidCopy(PSID src, PSID *dst)
{
    DWORD len;
    PSID copy;

    if (!dst)
        return E_INVALIDARG;
    *dst = NULL;
    if (!src)
        return S_OK;
    if (!IsValidSid(src))
        return E_INVALIDARG;
    len = GetLengthSid(src);
    copy = polio_alloc(len);
    if (!copy)
        return E_OUTOFMEMORY;
    if (!CopySid(len, copy, src))
    {
        DWORD err = GetLastError();
        polio_free(copy);
        return HRESULT_FROM_WIN32(err);
    }
    *dst = copy;
    return S_OK;
}

HRESULT WINAPI FwSidAndAttributesCopy(DWORD count, const SID_AND_ATTRIBUTES *src, SID_AND_ATTRIBUTES **dst)
{
    SID_AND_ATTRIBUTES *arr;
    DWORD i;
    HRESULT hr;

    if (!dst)
        return E_INVALIDARG;
    *dst = NULL;
    if (!count || !src)
        return S_OK;
    arr = polio_alloc(count * sizeof(SID_AND_ATTRIBUTES));
    if (!arr)
        return E_OUTOFMEMORY;
    for (i = 0; i < count; i++)
    {
        arr[i].Attributes = src[i].Attributes;
        hr = FwSidCopy(src[i].Sid, &arr[i].Sid);
        if (FAILED(hr))
        {
            while (i--)
                polio_free(arr[i].Sid);
            polio_free(arr);
            return hr;
        }
    }
    *dst = arr;
    return S_OK;
}

void WINAPI FwSidAndAttributesFree(DWORD count, SID_AND_ATTRIBUTES *sids)
{
    DWORD i;

    if (!sids)
        return;
    for (i = 0; i < count; i++)
        polio_free(sids[i].Sid);
    polio_free(sids);
}

HRESULT WINAPI FwSidsToString(DWORD count, PSID *sids, WCHAR **out_str)
{
    FIXME("(%lu, %p, %p) stub\n", count, sids, out_str);
    if (out_str) *out_str = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwStringToSids(const WCHAR *str, DWORD *count, PSID **sids)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(str), count, sids);
    if (count) *count = 0;
    if (sids) *sids = NULL;
    return S_OK;
}

HRESULT WINAPI SanitizeForPrivacy(WCHAR *str)
{
    TRACE("(%s)\n", debugstr_w(str));
    return S_OK;
}
