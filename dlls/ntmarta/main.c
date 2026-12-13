/*
 * Windows NT MARTA Access Control Provider (ntmarta.dll)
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
#include "aclapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntmarta);

static DWORD marta_extension_stub_table[16];

/***********************************************************************
 *      GetMartaExtensionInterface (ntmarta.@)
 */
void *WINAPI GetMartaExtensionInterface(void)
{
    FIXME("() stub\n");
    return marta_extension_stub_table;
}

/***********************************************************************
 *      EventNameFree (ntmarta.@)
 */
HLOCAL WINAPI EventNameFree(HLOCAL mem)
{
    TRACE("(%p)\n", mem);
    return LocalFree(mem);
}

/***********************************************************************
 *      EventGuidToName (ntmarta.@)
 */
DWORD WINAPI EventGuidToName(const GUID *guid, void *reserved, WCHAR **name)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_guid(guid), reserved, name);
    if (!guid || !name)
        return ERROR_INVALID_PARAMETER;
    *name = NULL;
    return ERROR_NOT_FOUND;
}

/***********************************************************************
 *      AccRewriteGetExplicitEntriesFromAcl (ntmarta.@)
 */
DWORD WINAPI AccRewriteGetExplicitEntriesFromAcl(PACL acl, ULONG *count, PEXPLICIT_ACCESS_W *entries)
{
    TRACE("(%p, %p, %p)\n", acl, count, entries);
    return GetExplicitEntriesFromAclW(acl, count, entries);
}

/***********************************************************************
 *      AccRewriteSetEntriesInAcl (ntmarta.@)
 */
DWORD WINAPI AccRewriteSetEntriesInAcl(ULONG count, PEXPLICIT_ACCESS_W entries, PACL old_acl, PACL *new_acl)
{
    TRACE("(%lu, %p, %p, %p)\n", count, entries, old_acl, new_acl);
    return SetEntriesInAclW(count, entries, old_acl, new_acl);
}

/***********************************************************************
 *      AccRewriteGetHandleRights (ntmarta.@)
 */
DWORD WINAPI AccRewriteGetHandleRights(HANDLE handle, SE_OBJECT_TYPE obj_type,
                                       SECURITY_INFORMATION sec_info, PSID *owner,
                                       PSID *group, PACL *dacl, PACL *sacl,
                                       PSECURITY_DESCRIPTOR *sd)
{
    TRACE("(%p, %u, %#lx, %p, %p, %p, %p, %p)\n", handle, obj_type, sec_info, owner, group, dacl, sacl, sd);
    return GetSecurityInfo(handle, obj_type, sec_info, owner, group, dacl, sacl, sd);
}

/***********************************************************************
 *      AccRewriteGetNamedRights (ntmarta.@)
 */
DWORD WINAPI AccRewriteGetNamedRights(LPWSTR obj_name, SE_OBJECT_TYPE obj_type,
                                      SECURITY_INFORMATION sec_info, PSID *owner,
                                      PSID *group, PACL *dacl, PACL *sacl,
                                      PSECURITY_DESCRIPTOR *sd)
{
    TRACE("(%s, %u, %#lx, %p, %p, %p, %p, %p)\n", debugstr_w(obj_name), obj_type, sec_info, owner, group, dacl, sacl, sd);
    return GetNamedSecurityInfoW(obj_name, obj_type, sec_info, owner, group, dacl, sacl, sd);
}

/***********************************************************************
 *      AccRewriteSetHandleRights (ntmarta.@)
 */
DWORD WINAPI AccRewriteSetHandleRights(HANDLE handle, SE_OBJECT_TYPE obj_type,
                                       SECURITY_INFORMATION sec_info, PSECURITY_DESCRIPTOR sd)
{
    FIXME("(%p, %u, %#lx, %p) stub\n", handle, obj_type, sec_info, sd);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccRewriteSetNamedRights (ntmarta.@)
 */
DWORD WINAPI AccRewriteSetNamedRights(LPWSTR obj_name, SE_OBJECT_TYPE obj_type,
                                      SECURITY_INFORMATION sec_info, PSECURITY_DESCRIPTOR sd,
                                      BOOL skip_inherit)
{
    FIXME("(%s, %u, %#lx, %p, %d) stub\n", debugstr_w(obj_name), obj_type, sec_info, sd, skip_inherit);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccConvertAccessMaskToActrlAccess (ntmarta.@)
 */
DWORD WINAPI AccConvertAccessMaskToActrlAccess(ACCESS_MASK mask, SE_OBJECT_TYPE obj_type,
                                               ULONG flags, void *actrl_access)
{
    FIXME("(%#lx, %u, %#lx, %p) stub\n", mask, obj_type, flags, actrl_access);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccConvertAccessToSD (ntmarta.@)
 */
DWORD WINAPI AccConvertAccessToSD(SE_OBJECT_TYPE obj_type, SECURITY_INFORMATION sec_info,
                                  LPCWSTR server, void *access_list, void *audit_list,
                                  void *owner, void *group, PSECURITY_DESCRIPTOR *sd,
                                  ULONG *sd_size)
{
    FIXME("(%u, %#lx, %s, %p, %p, %p, %p, %p, %p) stub\n", obj_type, sec_info,
          debugstr_w(server), access_list, audit_list, owner, group, sd, sd_size);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccConvertAccessToSecurityDescriptor (ntmarta.@)
 */
DWORD WINAPI AccConvertAccessToSecurityDescriptor(void *access_list, void *audit_list,
                                                  LPCWSTR owner, LPCWSTR group,
                                                  PSECURITY_DESCRIPTOR *sd)
{
    FIXME("(%p, %p, %s, %s, %p) stub\n", access_list, audit_list, debugstr_w(owner), debugstr_w(group), sd);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccConvertAclToAccess (ntmarta.@)
 */
DWORD WINAPI AccConvertAclToAccess(PACL acl, void *access_list, void *reserved)
{
    FIXME("(%p, %p, %p) stub\n", acl, access_list, reserved);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccConvertSDToAccess (ntmarta.@)
 */
DWORD WINAPI AccConvertSDToAccess(SE_OBJECT_TYPE obj_type, PSECURITY_DESCRIPTOR sd,
                                  void **access_list, void **audit_list,
                                  WCHAR **owner, WCHAR **group)
{
    FIXME("(%u, %p, %p, %p, %p, %p) stub\n", obj_type, sd, access_list, audit_list, owner, group);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccFreeIndexArray (ntmarta.@)
 */
DWORD WINAPI AccFreeIndexArray(void *inherit_array, ULONG ace_count, void *op_fn)
{
    FIXME("(%p, %lu, %p) stub\n", inherit_array, ace_count, op_fn);
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      AccGetAccessForTrustee (ntmarta.@)
 */
DWORD WINAPI AccGetAccessForTrustee(LPCWSTR server, void *trustee, SE_OBJECT_TYPE obj_type,
                                    PACL acl, ACCESS_MASK *allowed, ACCESS_MASK *denied)
{
    FIXME("(%s, %p, %u, %p, %p, %p) stub\n", debugstr_w(server), trustee, obj_type, acl, allowed, denied);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccGetExplicitEntries (ntmarta.@)
 */
DWORD WINAPI AccGetExplicitEntries(void *arg1, void *arg2, void *arg3,
                                   void *arg4, void *arg5, void *arg6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4, arg5, arg6);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccGetInheritanceSource (ntmarta.@)
 */
DWORD WINAPI AccGetInheritanceSource(LPWSTR obj_name, SE_OBJECT_TYPE obj_type,
                                     SECURITY_INFORMATION sec_info, BOOL container,
                                     GUID **obj_types, DWORD guid_count, PACL acl,
                                     void *pfn_array, PGENERIC_MAPPING generic_mapping,
                                     void *inherit_array)
{
    FIXME("(%s, %u, %#lx, %d, %p, %lu, %p, %p, %p, %p) stub\n", debugstr_w(obj_name),
          obj_type, sec_info, container, obj_types, guid_count, acl, pfn_array, generic_mapping, inherit_array);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccLookupAccountName (ntmarta.@)
 */
DWORD WINAPI AccLookupAccountName(LPCWSTR server, void *name, void *sid, void *sid_len, void *use)
{
    FIXME("(%s, %p, %p, %p, %p) stub\n", debugstr_w(server), name, sid, sid_len, use);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccLookupAccountSid (ntmarta.@)
 */
DWORD WINAPI AccLookupAccountSid(PSID sid, void *server, void *name, void *use)
{
    FIXME("(%p, %p, %p, %p) stub\n", sid, server, name, use);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccLookupAccountTrustee (ntmarta.@)
 */
DWORD WINAPI AccLookupAccountTrustee(LPCWSTR server, void *sid, void *trustee)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(server), sid, trustee);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvCancelOperation (ntmarta.@)
 */
DWORD WINAPI AccProvCancelOperation(void *overlapped)
{
    FIXME("(%p) stub\n", overlapped);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvGetAccessInfoPerObjectType (ntmarta.@)
 */
DWORD WINAPI AccProvGetAccessInfoPerObjectType(LPCWSTR obj_name, SE_OBJECT_TYPE obj_type,
                                               SECURITY_INFORMATION sec_info, void *arg4,
                                               void *arg5, void *arg6, void *arg7, void *arg8)
{
    FIXME("(%s, %u, %#lx, %p, %p, %p, %p, %p) stub\n", debugstr_w(obj_name), obj_type, sec_info, arg4, arg5, arg6, arg7, arg8);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvGetAllRights (ntmarta.@)
 */
DWORD WINAPI AccProvGetAllRights(LPCWSTR obj_name, SE_OBJECT_TYPE obj_type, LPCWSTR prop_name,
                                 void *arg4, void *arg5, void *arg6, void *arg7)
{
    FIXME("(%s, %u, %s, %p, %p, %p, %p) stub\n", debugstr_w(obj_name), obj_type, debugstr_w(prop_name), arg4, arg5, arg6, arg7);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvGetCapabilities (ntmarta.@)
 */
DWORD WINAPI AccProvGetCapabilities(ULONG flags, ULONG *caps)
{
    TRACE("(%#lx, %p)\n", flags, caps);
    if (!caps)
        return ERROR_INVALID_PARAMETER;
    *caps = 0;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      AccProvGetOperationResults (ntmarta.@)
 */
DWORD WINAPI AccProvGetOperationResults(void *overlapped, DWORD *result, BOOL *wait)
{
    FIXME("(%p, %p, %p) stub\n", overlapped, result, wait);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvGetTrusteesAccess (ntmarta.@)
 */
DWORD WINAPI AccProvGetTrusteesAccess(LPCWSTR obj_name, SE_OBJECT_TYPE obj_type,
                                      void *trustee, void *access)
{
    FIXME("(%s, %u, %p, %p) stub\n", debugstr_w(obj_name), obj_type, trustee, access);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvGrantAccessRights (ntmarta.@)
 */
DWORD WINAPI AccProvGrantAccessRights(LPCWSTR obj_name, SE_OBJECT_TYPE obj_type,
                                      void *access_list, void *audit_list, void *overlapped)
{
    FIXME("(%s, %u, %p, %p, %p) stub\n", debugstr_w(obj_name), obj_type, access_list, audit_list, overlapped);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvHandleGetAccessInfoPerObjectType (ntmarta.@)
 */
DWORD WINAPI AccProvHandleGetAccessInfoPerObjectType(HANDLE handle, SE_OBJECT_TYPE obj_type,
                                                     SECURITY_INFORMATION sec_info, void *arg4,
                                                     void *arg5, void *arg6, void *arg7, void *arg8)
{
    FIXME("(%p, %u, %#lx, %p, %p, %p, %p, %p) stub\n", handle, obj_type, sec_info, arg4, arg5, arg6, arg7, arg8);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvHandleGetAllRights (ntmarta.@)
 */
DWORD WINAPI AccProvHandleGetAllRights(HANDLE handle, SE_OBJECT_TYPE obj_type, LPCWSTR prop_name,
                                       void *arg4, void *arg5, void *arg6, void *arg7)
{
    FIXME("(%p, %u, %s, %p, %p, %p, %p) stub\n", handle, obj_type, debugstr_w(prop_name), arg4, arg5, arg6, arg7);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvHandleGetTrusteesAccess (ntmarta.@)
 */
DWORD WINAPI AccProvHandleGetTrusteesAccess(HANDLE handle, SE_OBJECT_TYPE obj_type,
                                            void *trustee, void *access)
{
    FIXME("(%p, %u, %p, %p) stub\n", handle, obj_type, trustee, access);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvHandleGrantAccessRights (ntmarta.@)
 */
DWORD WINAPI AccProvHandleGrantAccessRights(HANDLE handle, SE_OBJECT_TYPE obj_type,
                                            void *access_list, void *audit_list, void *overlapped)
{
    FIXME("(%p, %u, %p, %p, %p) stub\n", handle, obj_type, access_list, audit_list, overlapped);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvHandleIsAccessAudited (ntmarta.@)
 */
DWORD WINAPI AccProvHandleIsAccessAudited(HANDLE handle, SE_OBJECT_TYPE obj_type, LPCWSTR prop_name,
                                          void *trustee, ACCESS_MASK rights, BOOL *audit_success,
                                          BOOL *audit_failure)
{
    FIXME("(%p, %u, %s, %p, %#lx, %p, %p) stub\n", handle, obj_type, debugstr_w(prop_name),
          trustee, rights, audit_success, audit_failure);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvHandleIsObjectAccessible (ntmarta.@)
 */
DWORD WINAPI AccProvHandleIsObjectAccessible(HANDLE handle, SE_OBJECT_TYPE obj_type)
{
    FIXME("(%p, %u) stub\n", handle, obj_type);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvHandleRevokeAccessRights (ntmarta.@)
 */
DWORD WINAPI AccProvHandleRevokeAccessRights(HANDLE handle, SE_OBJECT_TYPE obj_type,
                                             LPCWSTR prop_name, ULONG count,
                                             void *trustees, void *overlapped)
{
    FIXME("(%p, %u, %s, %lu, %p, %p) stub\n", handle, obj_type, debugstr_w(prop_name), count, trustees, overlapped);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvHandleRevokeAuditRights (ntmarta.@)
 */
DWORD WINAPI AccProvHandleRevokeAuditRights(HANDLE handle, SE_OBJECT_TYPE obj_type,
                                            LPCWSTR prop_name, ULONG count,
                                            void *trustees, void *overlapped)
{
    FIXME("(%p, %u, %s, %lu, %p, %p) stub\n", handle, obj_type, debugstr_w(prop_name), count, trustees, overlapped);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvHandleSetAccessRights (ntmarta.@)
 */
DWORD WINAPI AccProvHandleSetAccessRights(HANDLE handle, SE_OBJECT_TYPE obj_type,
                                          SECURITY_INFORMATION sec_info, void *owner,
                                          void *group, void *access_list, void *audit_list,
                                          void *overlapped)
{
    FIXME("(%p, %u, %#lx, %p, %p, %p, %p, %p) stub\n", handle, obj_type, sec_info, owner, group, access_list, audit_list, overlapped);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvIsAccessAudited (ntmarta.@)
 */
DWORD WINAPI AccProvIsAccessAudited(LPCWSTR obj_name, SE_OBJECT_TYPE obj_type, LPCWSTR prop_name,
                                    void *trustee, ACCESS_MASK rights, BOOL *audit_success,
                                    BOOL *audit_failure)
{
    FIXME("(%s, %u, %s, %p, %#lx, %p, %p) stub\n", debugstr_w(obj_name), obj_type,
          debugstr_w(prop_name), trustee, rights, audit_success, audit_failure);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvIsObjectAccessible (ntmarta.@)
 */
DWORD WINAPI AccProvIsObjectAccessible(LPCWSTR obj_name, SE_OBJECT_TYPE obj_type)
{
    FIXME("(%s, %u) stub\n", debugstr_w(obj_name), obj_type);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvRevokeAccessRights (ntmarta.@)
 */
DWORD WINAPI AccProvRevokeAccessRights(LPCWSTR obj_name, SE_OBJECT_TYPE obj_type,
                                       LPCWSTR prop_name, ULONG count,
                                       void *trustees, void *overlapped)
{
    FIXME("(%s, %u, %s, %lu, %p, %p) stub\n", debugstr_w(obj_name), obj_type, debugstr_w(prop_name), count, trustees, overlapped);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvRevokeAuditRights (ntmarta.@)
 */
DWORD WINAPI AccProvRevokeAuditRights(LPCWSTR obj_name, SE_OBJECT_TYPE obj_type,
                                      LPCWSTR prop_name, ULONG count,
                                      void *trustees, void *overlapped)
{
    FIXME("(%s, %u, %s, %lu, %p, %p) stub\n", debugstr_w(obj_name), obj_type, debugstr_w(prop_name), count, trustees, overlapped);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccProvSetAccessRights (ntmarta.@)
 */
DWORD WINAPI AccProvSetAccessRights(LPCWSTR obj_name, SE_OBJECT_TYPE obj_type,
                                    SECURITY_INFORMATION sec_info, void *owner,
                                    void *group, void *access_list, void *audit_list,
                                    void *overlapped)
{
    FIXME("(%s, %u, %#lx, %p, %p, %p, %p, %p) stub\n", debugstr_w(obj_name), obj_type, sec_info, owner, group, access_list, audit_list, overlapped);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccSetEntriesInAList (ntmarta.@)
 */
DWORD WINAPI AccSetEntriesInAList(ULONG count, void *entries, ULONG mode, ULONG flags,
                                  LPCWSTR obj_name, void *old_list, void *new_list, void *reserved)
{
    FIXME("(%lu, %p, %lu, %#lx, %s, %p, %p, %p) stub\n", count, entries, mode, flags,
          debugstr_w(obj_name), old_list, new_list, reserved);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *      AccTreeResetNamedSecurityInfo (ntmarta.@)
 */
DWORD WINAPI AccTreeResetNamedSecurityInfo(LPWSTR obj_name, SE_OBJECT_TYPE obj_type,
                                           SECURITY_INFORMATION sec_info, PSID owner,
                                           PSID group, PACL dacl, PACL sacl,
                                           BOOL keep_explicit, void *progress_fn,
                                           ULONG invoke_setting, void *args)
{
    FIXME("(%s, %u, %#lx, %p, %p, %p, %p, %d, %p, %lu, %p) stub\n", debugstr_w(obj_name),
          obj_type, sec_info, owner, group, dacl, sacl, keep_explicit, progress_fn, invoke_setting, args);
    return ERROR_CALL_NOT_IMPLEMENTED;
}
