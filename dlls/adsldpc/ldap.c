/*
 * Active Directory Service Interfaces LDAP C Client - LDAP & Schema helpers
 *
 * Copyright 2026 Wine Contributors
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
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(adsldpc);

LPVOID WINAPI AllocADsMem(DWORD cb);
BOOL WINAPI FreeADsMem(LPVOID mem);

/* Type conversion & free helpers */

void WINAPI AdsTypeFreeAdsObjects(void *objects, DWORD count)
{
    TRACE("(%p, %lu)\n", objects, count);
    FreeADsMem(objects);
}

HRESULT WINAPI AdsTypeToLdapTypeCopyConstruct(void *ads_objs, DWORD num_objs, void **ldap_objs,
                                              DWORD *syntax_id, void *unused)
{
    FIXME("(%p, %lu, %p, %p, %p): stub\n", ads_objs, num_objs, ldap_objs, syntax_id, unused);
    if (ldap_objs) *ldap_objs = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI AdsTypeToLdapTypeCopyDNWithBinary(void *src, void *dst, DWORD *unused)
{
    FIXME("(%p, %p, %p): stub\n", src, dst, unused);
    return E_NOTIMPL;
}

HRESULT WINAPI AdsTypeToLdapTypeCopyDNWithString(void *src, void *dst, DWORD *unused)
{
    FIXME("(%p, %p, %p): stub\n", src, dst, unused);
    return E_NOTIMPL;
}

HRESULT WINAPI AdsTypeToLdapTypeCopyGeneralizedTime(void *src, void *dst, DWORD *unused)
{
    FIXME("(%p, %p, %p): stub\n", src, dst, unused);
    return E_NOTIMPL;
}

HRESULT WINAPI AdsTypeToLdapTypeCopyTime(void *src, void *dst, DWORD *unused)
{
    FIXME("(%p, %p, %p): stub\n", src, dst, unused);
    return E_NOTIMPL;
}

HRESULT WINAPI LdapTypeBinaryToString(const BYTE *src, DWORD len, LPWSTR *out)
{
    static const WCHAR hex[] = L"0123456789ABCDEF";
    LPWSTR s;
    DWORD i;
    TRACE("(%p, %lu, %p)\n", src, len, out);
    if (!out) return E_INVALIDARG;
    if (len && !src) return E_INVALIDARG;
    s = AllocADsMem((len * 2 + 1) * sizeof(WCHAR));
    if (!s) return E_OUTOFMEMORY;
    for (i = 0; i < len; i++)
    {
        s[i * 2]     = hex[(src[i] >> 4) & 0xf];
        s[i * 2 + 1] = hex[src[i] & 0xf];
    }
    s[len * 2] = 0;
    *out = s;
    return S_OK;
}

HRESULT WINAPI LdapTypeCopyConstruct(void *src, DWORD count, void **dst, DWORD *out_count)
{
    FIXME("(%p, %lu, %p, %p): stub\n", src, count, dst, out_count);
    if (dst) *dst = NULL;
    if (out_count) *out_count = 0;
    return E_NOTIMPL;
}

void WINAPI LdapTypeFreeLdapModList(void *mod_list)
{
    TRACE("(%p)\n", mod_list);
}

void WINAPI LdapTypeFreeLdapModObject(void *mod_obj)
{
    TRACE("(%p)\n", mod_obj);
}

void WINAPI LdapTypeFreeLdapObjects(void *objs)
{
    TRACE("(%p)\n", objs);
}

HRESULT WINAPI LdapTypeToAdsTypeCopyConstruct(void *ldap_objs, DWORD count, void **ads_objs,
                                              DWORD *out_count, void *creds, DWORD port, void *server)
{
    FIXME("(%p, %lu, %p, %p, %p, %lu, %p): stub\n", ldap_objs, count, ads_objs, out_count, creds, port, server);
    if (ads_objs) *ads_objs = NULL;
    if (out_count) *out_count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapTypeToAdsTypeDNWithBinary(void *src, void *dst)
{
    FIXME("(%p, %p): stub\n", src, dst);
    return E_NOTIMPL;
}

HRESULT WINAPI LdapTypeToAdsTypeDNWithString(void *src, void *dst)
{
    FIXME("(%p, %p): stub\n", src, dst);
    return E_NOTIMPL;
}

HRESULT WINAPI LdapTypeToAdsTypeGeneralizedTime(void *src, void *dst)
{
    FIXME("(%p, %p): stub\n", src, dst);
    return E_NOTIMPL;
}

HRESULT WINAPI LdapTypeToAdsTypeUTCTime(void *src, void *dst)
{
    FIXME("(%p, %p): stub\n", src, dst);
    return E_NOTIMPL;
}

/* BER / LDAP memory free wrappers */

void WINAPI BerBvFree(void *bv)
{
    TRACE("(%p)\n", bv);
}

HRESULT WINAPI BerEncodingQuotaControl(void *sid, DWORD sid_len, void **ber_val)
{
    FIXME("(%p, %lu, %p): stub\n", sid, sid_len, ber_val);
    if (ber_val) *ber_val = NULL;
    return E_NOTIMPL;
}

void WINAPI LdapAttributeFree(void *attr)
{
    TRACE("(%p)\n", attr);
}

ULONG WINAPI LdapControlFree(void *ctrl)
{
    TRACE("(%p)\n", ctrl);
    return 0;
}

ULONG WINAPI LdapControlsFree(void *ctrls)
{
    TRACE("(%p)\n", ctrls);
    return 0;
}

void WINAPI LdapMemFree(void *mem)
{
    TRACE("(%p)\n", mem);
}

ULONG WINAPI LdapMsgFree(void *msg)
{
    TRACE("(%p)\n", msg);
    return 0;
}

ULONG WINAPI LdapValueFree(void *vals)
{
    TRACE("(%p)\n", vals);
    return 0;
}

ULONG WINAPI LdapValueFreeLen(void *vals)
{
    TRACE("(%p)\n", vals);
    return 0;
}

/* LDAP connection, search, and read wrappers */

void WINAPI LdapCacheAddRef(void *ldp)
{
    TRACE("(%p)\n", ldp);
}

void WINAPI LdapCloseObject(void *ldp)
{
    TRACE("(%p)\n", ldp);
}

void WINAPI LdapcKeepHandleAround(void *ldp)
{
    TRACE("(%p)\n", ldp);
}

HRESULT WINAPI LdapcSetStickyServer(LPCWSTR domain, LPCWSTR server)
{
    FIXME("(%s, %s): stub\n", debugstr_w(domain), debugstr_w(server));
    return S_OK;
}

HRESULT WINAPI LdapOpenObject(LPCWSTR domain, LPCWSTR server, void **ldp, void *creds, DWORD port)
{
    FIXME("(%s, %s, %p, %p, %lu): stub\n", debugstr_w(domain), debugstr_w(server), ldp, creds, port);
    if (ldp) *ldp = NULL;
    return HRESULT_FROM_WIN32(ERROR_DS_SERVER_DOWN);
}

HRESULT WINAPI LdapOpenObject2(LPCWSTR domain, LPCWSTR server, LPCWSTR dn, void **ldp, void *creds, DWORD port)
{
    FIXME("(%s, %s, %s, %p, %p, %lu): stub\n", debugstr_w(domain), debugstr_w(server),
          debugstr_w(dn), ldp, creds, port);
    if (ldp) *ldp = NULL;
    return HRESULT_FROM_WIN32(ERROR_DS_SERVER_DOWN);
}

HRESULT WINAPI LdapAddS(void *ldp, LPCWSTR dn, void *attrs)
{
    FIXME("(%p, %s, %p): stub\n", ldp, debugstr_w(dn), attrs);
    return E_NOTIMPL;
}

HRESULT WINAPI LdapAddExtS(void *ldp, LPCWSTR dn, void *attrs, void *sctrl, void *cctrl)
{
    FIXME("(%p, %s, %p, %p, %p): stub\n", ldp, debugstr_w(dn), attrs, sctrl, cctrl);
    return E_NOTIMPL;
}

HRESULT WINAPI LdapCompareExt(void *ldp, LPCWSTR dn, LPCWSTR attr, LPCWSTR val, void *bval,
                              void *sctrl, void *cctrl)
{
    FIXME("(%p, %s, %s, %s, %p, %p, %p): stub\n", ldp, debugstr_w(dn), debugstr_w(attr),
          debugstr_w(val), bval, sctrl, cctrl);
    return E_NOTIMPL;
}

HRESULT WINAPI LdapDeleteS(void *ldp, LPCWSTR dn)
{
    FIXME("(%p, %s): stub\n", ldp, debugstr_w(dn));
    return E_NOTIMPL;
}

HRESULT WINAPI LdapDeleteExtS(void *ldp, LPCWSTR dn, void *sctrl, void *cctrl)
{
    FIXME("(%p, %s, %p, %p): stub\n", ldp, debugstr_w(dn), sctrl, cctrl);
    return E_NOTIMPL;
}

HRESULT WINAPI LdapModifyS(void *ldp, LPCWSTR dn, void *mods)
{
    FIXME("(%p, %s, %p): stub\n", ldp, debugstr_w(dn), mods);
    return E_NOTIMPL;
}

HRESULT WINAPI LdapModifyExtS(void *ldp, LPCWSTR dn, void *mods, void *sctrl, void *cctrl)
{
    FIXME("(%p, %s, %p, %p, %p): stub\n", ldp, debugstr_w(dn), mods, sctrl, cctrl);
    return E_NOTIMPL;
}

HRESULT WINAPI LdapModDnS(void *ldp, LPCWSTR dn, LPCWSTR new_rdn, BOOL del_old)
{
    FIXME("(%p, %s, %s, %d): stub\n", ldp, debugstr_w(dn), debugstr_w(new_rdn), del_old);
    return E_NOTIMPL;
}

HRESULT WINAPI LdapRenameExtS(void *ldp, LPCWSTR dn, LPCWSTR new_rdn, LPCWSTR new_parent,
                              BOOL del_old, void *sctrl, void *cctrl)
{
    FIXME("(%p, %s, %s, %s, %d, %p, %p): stub\n", ldp, debugstr_w(dn), debugstr_w(new_rdn),
          debugstr_w(new_parent), del_old, sctrl, cctrl);
    return E_NOTIMPL;
}

DWORD WINAPI LdapCountEntries(void *ldp, void *res)
{
    TRACE("(%p, %p)\n", ldp, res);
    return 0;
}

HRESULT WINAPI LdapFirstEntry(void *ldp, void *res, void **entry)
{
    FIXME("(%p, %p, %p): stub\n", ldp, res, entry);
    if (entry) *entry = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapNextEntry(void *ldp, void *entry, void **next)
{
    FIXME("(%p, %p, %p): stub\n", ldp, entry, next);
    if (next) *next = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapFirstAttribute(void *ldp, void *entry, void **ptr, LPWSTR *attr)
{
    FIXME("(%p, %p, %p, %p): stub\n", ldp, entry, ptr, attr);
    if (attr) *attr = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapNextAttribute(void *ldp, void *entry, void *ptr, LPWSTR *attr)
{
    FIXME("(%p, %p, %p, %p): stub\n", ldp, entry, ptr, attr);
    if (attr) *attr = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapGetDn(void *ldp, void *entry, LPWSTR *dn)
{
    FIXME("(%p, %p, %p): stub\n", ldp, entry, dn);
    if (dn) *dn = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapGetValues(void *ldp, void *entry, LPCWSTR attr, LPWSTR **vals, DWORD *count)
{
    FIXME("(%p, %p, %s, %p, %p): stub\n", ldp, entry, debugstr_w(attr), vals, count);
    if (vals) *vals = NULL;
    if (count) *count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapGetValuesLen(void *ldp, void *entry, LPCWSTR attr, void ***vals, DWORD *count)
{
    FIXME("(%p, %p, %s, %p, %p): stub\n", ldp, entry, debugstr_w(attr), vals, count);
    if (vals) *vals = NULL;
    if (count) *count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapCreatePageControl(void *ldp, ULONG page_size, void *cookie, UCHAR is_crit, void **ctrl)
{
    FIXME("(%p, %lu, %p, %u, %p): stub\n", ldp, page_size, cookie, is_crit, ctrl);
    if (ctrl) *ctrl = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapParsePageControl(void *ldp, void *ctrls, ULONG *total_count, void **cookie)
{
    FIXME("(%p, %p, %p, %p): stub\n", ldp, ctrls, total_count, cookie);
    if (total_count) *total_count = 0;
    if (cookie) *cookie = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapParseResult(void *ldp, void *res, ULONG *retcode, LPWSTR *matched_dn,
                               LPWSTR *err_msg, LPWSTR **referrals, void ***sctrls, BOOL freeit)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %d): stub\n", ldp, res, retcode, matched_dn,
          err_msg, referrals, sctrls, freeit);
    if (retcode) *retcode = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapResult(void *ldp, ULONG msgid, ULONG all, void *timeout, void **res, ULONG *res_type)
{
    FIXME("(%p, %lu, %lu, %p, %p, %p): stub\n", ldp, msgid, all, timeout, res, res_type);
    if (res) *res = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapSearch(void *ldp, LPCWSTR base, ULONG scope, LPCWSTR filter, LPWSTR *attrs,
                          ULONG attrs_only, ULONG *msgid)
{
    FIXME("(%p, %s, %lu, %s, %p, %lu, %p): stub\n", ldp, debugstr_w(base), scope,
          debugstr_w(filter), attrs, attrs_only, msgid);
    return E_NOTIMPL;
}

HRESULT WINAPI LdapSearchS(void *ldp, LPCWSTR base, ULONG scope, LPCWSTR filter, LPWSTR *attrs,
                           ULONG attrs_only, void **res)
{
    FIXME("(%p, %s, %lu, %s, %p, %lu, %p): stub\n", ldp, debugstr_w(base), scope,
          debugstr_w(filter), attrs, attrs_only, res);
    if (res) *res = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapSearchST(void *ldp, LPCWSTR base, ULONG scope, LPCWSTR filter, LPWSTR *attrs,
                            ULONG attrs_only, void *timeout, void **res)
{
    FIXME("(%p, %s, %lu, %s, %p, %lu, %p, %p): stub\n", ldp, debugstr_w(base), scope,
          debugstr_w(filter), attrs, attrs_only, timeout, res);
    if (res) *res = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapSearchExtS(void *ldp, LPCWSTR base, ULONG scope, LPCWSTR filter, LPWSTR *attrs,
                              ULONG attrs_only, void *sctrls, void *cctrls, void *timeout,
                              ULONG size_limit, void **res)
{
    FIXME("(%p, %s, %lu, %s, ...): stub\n", ldp, debugstr_w(base), scope, debugstr_w(filter));
    if (res) *res = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapSearchInitPage(void *ldp, LPCWSTR base, ULONG scope, LPCWSTR filter, LPWSTR *attrs,
                                  ULONG attrs_only, void *sctrls, void *cctrls, ULONG page_time_limit,
                                  ULONG total_size_limit, void *sort_keys, void **search_block)
{
    FIXME("(%p, %s, %lu, %s, ...): stub\n", ldp, debugstr_w(base), scope, debugstr_w(filter));
    if (search_block) *search_block = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapGetNextPageS(void *ldp, void *search_block, void *timeout, ULONG page_size,
                                ULONG *total_count, void **res)
{
    FIXME("(%p, %p, %p, %lu, %p, %p): stub\n", ldp, search_block, timeout, page_size, total_count, res);
    if (total_count) *total_count = 0;
    if (res) *res = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapSearchAbandonPage(void *ldp, void *search_block)
{
    TRACE("(%p, %p)\n", ldp, search_block);
    return S_OK;
}

HRESULT WINAPI LdapReadAttribute(LPCWSTR server, LPCWSTR dn, LPCWSTR attr, void **vals,
                                 DWORD *count, DWORD port, void *creds)
{
    FIXME("(%s, %s, %s, %p, %p, %lu, %p): stub\n", debugstr_w(server), debugstr_w(dn),
          debugstr_w(attr), vals, count, port, creds);
    if (vals) *vals = NULL;
    if (count) *count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapReadAttribute2(LPCWSTR server, LPCWSTR dn, LPCWSTR attr, void **vals,
                                  DWORD *count, DWORD port, void *creds, DWORD flags, void *ctrl)
{
    FIXME("(%s, %s, %s, ...): stub\n", debugstr_w(server), debugstr_w(dn), debugstr_w(attr));
    if (vals) *vals = NULL;
    if (count) *count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapReadAttributeFast(void *ldp, LPCWSTR dn, LPCWSTR attr, void **vals, DWORD *count)
{
    FIXME("(%p, %s, %s, %p, %p): stub\n", ldp, debugstr_w(dn), debugstr_w(attr), vals, count);
    if (vals) *vals = NULL;
    if (count) *count = 0;
    return E_NOTIMPL;
}

void WINAPI LdapInitializeSearchPreferences(void *pref, BOOL is_gc)
{
    TRACE("(%p, %d)\n", pref, is_gc);
    if (pref) memset(pref, 0, 92);
}

DWORD WINAPI LdapGetSyntaxIdOfAttribute(LPCWSTR attr)
{
    TRACE("(%s)\n", debugstr_w(attr));
    return 3; /* ADSTYPE_CASE_IGNORE_STRING */
}

HRESULT WINAPI LdapGetSyntaxOfAttributeOnServer(LPCWSTR server, LPCWSTR attr, DWORD *syntax_id,
                                                void *creds, DWORD port, BOOL flags)
{
    FIXME("(%s, %s, %p, %p, %lu, %d): stub\n", debugstr_w(server), debugstr_w(attr),
          syntax_id, creds, port, flags);
    if (syntax_id) *syntax_id = 3;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapGetSchemaObjectCount(LPCWSTR server, LPCWSTR obj_type, DWORD *count,
                                        DWORD port, void *creds)
{
    FIXME("(%s, %s, %p, %lu, %p): stub\n", debugstr_w(server), debugstr_w(obj_type), count, port, creds);
    if (count) *count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapGetSubSchemaSubEntryPath(LPCWSTR server, LPWSTR *path, void *creds, DWORD port)
{
    FIXME("(%s, %p, %p, %lu): stub\n", debugstr_w(server), path, creds, port);
    if (path) *path = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapIsClassNameValidOnServer(LPCWSTR server, LPCWSTR class_name, BOOL *valid,
                                            DWORD port, void *creds)
{
    FIXME("(%s, %s, %p, %lu, %p): stub\n", debugstr_w(server), debugstr_w(class_name), valid, port, creds);
    if (valid) *valid = FALSE;
    return E_NOTIMPL;
}

HRESULT WINAPI LdapMakeSchemaCacheObsolete(LPCWSTR server, void *creds, DWORD port)
{
    TRACE("(%s, %p, %lu)\n", debugstr_w(server), creds, port);
    return S_OK;
}

HRESULT WINAPI LdapCrackUserDNtoNTLMUser2(LPCWSTR dn, LPWSTR *domain, LPWSTR *user)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_w(dn), domain, user);
    if (domain) *domain = NULL;
    if (user) *user = NULL;
    return E_NOTIMPL;
}

/* Server discovery / control capability helpers */

HRESULT WINAPI GetDefaultServer(DWORD flags, DWORD verify, LPCWSTR domain, LPCWSTR site,
                                LPWSTR *server, DWORD len, void *creds)
{
    FIXME("(%#lx, %lu, %s, %s, %p, %lu, %p): stub\n", flags, verify, debugstr_w(domain),
          debugstr_w(site), server, len, creds);
    if (server) *server = NULL;
    return HRESULT_FROM_WIN32(ERROR_NO_SUCH_DOMAIN);
}

HRESULT WINAPI GetDomainDNSNameForDomain(LPCWSTR domain, DWORD flags, LPCWSTR site,
                                         LPWSTR dns_name, DWORD *len, DWORD verify, void *creds)
{
    FIXME("(%s, %#lx, %s, %p, %p, %lu, %p): stub\n", debugstr_w(domain), flags,
          debugstr_w(site), dns_name, len, verify, creds);
    return HRESULT_FROM_WIN32(ERROR_NO_SUCH_DOMAIN);
}

HRESULT WINAPI ReadPagingSupportedAttr(LPCWSTR server, BOOL *supported, void *creds, DWORD port)
{
    FIXME("(%s, %p, %p, %lu): stub\n", debugstr_w(server), supported, creds, port);
    if (supported) *supported = FALSE;
    return S_OK;
}

HRESULT WINAPI ReadSecurityDescriptorControlType(LPCWSTR server, DWORD *type, void *creds, DWORD port)
{
    FIXME("(%s, %p, %p, %lu): stub\n", debugstr_w(server), type, creds, port);
    if (type) *type = 0;
    return S_OK;
}

HRESULT WINAPI ReadServerSupportsIsADAMControl(LPCWSTR server, BOOL *supported, void *creds, DWORD port)
{
    FIXME("(%s, %p, %p, %lu): stub\n", debugstr_w(server), supported, creds, port);
    if (supported) *supported = FALSE;
    return S_OK;
}

HRESULT WINAPI ReadServerSupportsIsADControl(LPCWSTR server, BOOL *supported, void *creds, DWORD port)
{
    FIXME("(%s, %p, %p, %lu): stub\n", debugstr_w(server), supported, creds, port);
    if (supported) *supported = FALSE;
    return S_OK;
}

HRESULT WINAPI UnMarshallLDAPToLDAPSynID(LPCWSTR attr, DWORD syntax_id, void *src, DWORD *count, void **dst)
{
    FIXME("(%s, %lu, %p, %p, %p): stub\n", debugstr_w(attr), syntax_id, src, count, dst);
    if (count) *count = 0;
    if (dst) *dst = NULL;
    return E_NOTIMPL;
}

/* Schema Cache APIs */

HRESULT WINAPI SchemaOpen(LPCWSTR server, void **schema, void *creds, DWORD port)
{
    FIXME("(%s, %p, %p, %lu): stub\n", debugstr_w(server), schema, creds, port);
    if (schema) *schema = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SchemaAddRef(void *schema)
{
    TRACE("(%p)\n", schema);
    return S_OK;
}

HRESULT WINAPI SchemaClose(void **schema)
{
    TRACE("(%p)\n", schema);
    if (schema) *schema = NULL;
    return S_OK;
}

HRESULT WINAPI SchemaGetClassInfo(void *schema, LPCWSTR name, void **info)
{
    FIXME("(%p, %s, %p): stub\n", schema, debugstr_w(name), info);
    if (info) *info = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SchemaGetClassInfoByIndex(void *schema, DWORD index, void **info)
{
    FIXME("(%p, %lu, %p): stub\n", schema, index, info);
    if (info) *info = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SchemaGetObjectCount(void *schema, DWORD *classes, DWORD *props)
{
    FIXME("(%p, %p, %p): stub\n", schema, classes, props);
    if (classes) *classes = 0;
    if (props) *props = 0;
    return S_OK;
}

HRESULT WINAPI SchemaGetPropertyInfo(void *schema, LPCWSTR name, void **info)
{
    FIXME("(%p, %s, %p): stub\n", schema, debugstr_w(name), info);
    if (info) *info = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SchemaGetPropertyInfoByIndex(void *schema, DWORD index, void **info)
{
    FIXME("(%p, %lu, %p): stub\n", schema, index, info);
    if (info) *info = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SchemaGetStringsFromStringTable(void *schema, DWORD *ids, LPWSTR *out, DWORD count)
{
    FIXME("(%p, %p, %p, %lu): stub\n", schema, ids, out, count);
    return E_NOTIMPL;
}

HRESULT WINAPI SchemaGetSyntaxOfAttribute(void *schema, LPCWSTR attr, DWORD *syntax_id)
{
    FIXME("(%p, %s, %p): stub\n", schema, debugstr_w(attr), syntax_id);
    if (syntax_id) *syntax_id = 3;
    return E_NOTIMPL;
}

HRESULT WINAPI SchemaIsClassAContainer(void *schema, LPCWSTR name, BOOL *is_container)
{
    FIXME("(%p, %s, %p): stub\n", schema, debugstr_w(name), is_container);
    if (is_container) *is_container = FALSE;
    return S_OK;
}
