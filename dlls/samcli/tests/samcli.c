/*
 * Conformance tests for samcli.dll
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
#include "lmcons.h"
#include "lmerr.h"
#include "lmaccess.h"
#include "lmapibuf.h"
#include "wine/test.h"

static NET_API_STATUS (WINAPI *pNetUserGetInternetIdentityInfo)(LPCWSTR, LPCWSTR, DWORD, LPBYTE *);

static void test_exports_and_forwarding(void)
{
    static const char *forwarded_exports[] =
    {
        "NetGetDisplayInformationIndex",
        "NetGroupAdd",
        "NetGroupAddUser",
        "NetGroupDel",
        "NetGroupDelUser",
        "NetGroupEnum",
        "NetGroupGetInfo",
        "NetGroupGetUsers",
        "NetGroupSetInfo",
        "NetGroupSetUsers",
        "NetLocalGroupAdd",
        "NetLocalGroupAddMember",
        "NetLocalGroupAddMembers",
        "NetLocalGroupDel",
        "NetLocalGroupDelMember",
        "NetLocalGroupDelMembers",
        "NetLocalGroupEnum",
        "NetLocalGroupGetInfo",
        "NetLocalGroupGetMembers",
        "NetLocalGroupSetInfo",
        "NetLocalGroupSetMembers",
        "NetQueryDisplayInformation",
        "NetUserAdd",
        "NetUserChangePassword",
        "NetUserDel",
        "NetUserEnum",
        "NetUserGetGroups",
        "NetUserGetInfo",
        "NetUserGetLocalGroups",
        "NetUserModalsGet",
        "NetUserModalsSet",
        "NetUserSetGroups",
        "NetUserSetInfo",
        "NetValidatePasswordPolicy",
        "NetValidatePasswordPolicyFree",
    };
    HMODULE hsam, hnet;
    DWORD i;
    FARPROC p1, p2;

    hsam = LoadLibraryA("samcli.dll");
    ok(hsam != NULL, "Failed to load samcli.dll: %lu\n", GetLastError());
    hnet = LoadLibraryA("netapi32.dll");
    ok(hnet != NULL, "Failed to load netapi32.dll: %lu\n", GetLastError());
    if (!hsam || !hnet) return;

    for (i = 0; i < ARRAY_SIZE(forwarded_exports); i++)
    {
        p1 = GetProcAddress(hsam, forwarded_exports[i]);
        p2 = GetProcAddress(hnet, forwarded_exports[i]);
        ok(p1 != NULL, "samcli missing %s\n", forwarded_exports[i]);
        ok(p2 != NULL, "netapi32 missing %s\n", forwarded_exports[i]);
        ok(p1 == p2, "netapi32.%s (%p) != samcli.%s (%p)\n",
           forwarded_exports[i], p2, forwarded_exports[i], p1);
    }

    p1 = GetProcAddress(hsam, "NetUserGetInternetIdentityInfo");
    p2 = GetProcAddress(hnet, "NetUserGetInternetIdentityInfo");
    ok(p1 != NULL, "samcli missing NetUserGetInternetIdentityInfo\n");
    ok(p2 == NULL, "netapi32 unexpectedly exports NetUserGetInternetIdentityInfo\n");
    pNetUserGetInternetIdentityInfo = (void *)p1;

    FreeLibrary(hnet);
    FreeLibrary(hsam);
}

static void test_server_name_validation(void)
{
    WCHAR comp[MAX_COMPUTERNAME_LENGTH + 1];
    WCHAR unc_comp[MAX_COMPUTERNAME_LENGTH + 4];
    DWORD len = ARRAY_SIZE(comp), read, total;
    LPBYTE buf = NULL;
    NET_API_STATUS rc;

    ok(GetComputerNameW(comp, &len), "GetComputerNameW failed\n");
    wcscpy(unc_comp, L"\\\\");
    wcscat(unc_comp, comp);

    /* Valid local aliases */
    rc = NetUserGetInfo(NULL, L"Administrator", 0, &buf);
    ok(rc == NERR_Success, "NULL server got %lu\n", rc);
    NetApiBufferFree(buf);

    rc = NetUserGetInfo(L"", L"Administrator", 0, &buf);
    ok(rc == NERR_Success, "empty server got %lu\n", rc);
    NetApiBufferFree(buf);

    rc = NetUserGetInfo(L".", L"Administrator", 0, &buf);
    ok(rc == NERR_Success, "dot server got %lu\n", rc);
    NetApiBufferFree(buf);

    rc = NetUserGetInfo(L"\\\\.", L"Administrator", 0, &buf);
    ok(rc == NERR_Success, "unc dot server got %lu\n", rc);
    NetApiBufferFree(buf);

    rc = NetUserGetInfo(L"localhost", L"Administrator", 0, &buf);
    ok(rc == NERR_Success, "localhost server got %lu\n", rc);
    NetApiBufferFree(buf);

    rc = NetUserGetInfo(L"\\\\localhost", L"Administrator", 0, &buf);
    ok(rc == NERR_Success, "unc localhost server got %lu\n", rc);
    NetApiBufferFree(buf);

    rc = NetUserGetInfo(unc_comp, L"Administrator", 0, &buf);
    ok(rc == NERR_Success, "local unc computer got %lu\n", rc);
    NetApiBufferFree(buf);

    /* Syntactically invalid server names -> ERROR_INVALID_NAME */
    rc = NetUserGetInfo(L"\\", L"Administrator", 0, &buf);
    ok(rc == ERROR_INVALID_NAME, "single slash got %lu\n", rc);
    rc = NetUserGetInfo(L"\\\\", L"Administrator", 0, &buf);
    ok(rc == ERROR_INVALID_NAME, "double slash got %lu\n", rc);
    rc = NetUserGetInfo(L"\\\\\\bad", L"Administrator", 0, &buf);
    ok(rc == ERROR_INVALID_NAME, "triple slash got %lu\n", rc);
    rc = NetUserGetInfo(L"\\\\host\\", L"Administrator", 0, &buf);
    ok(rc == ERROR_INVALID_NAME, "trailing slash got %lu\n", rc);

    /* Remote/bad network paths -> ERROR_BAD_NETPATH */
    rc = NetUserGetInfo(L"\\\\Ba  path", L"Administrator", 0, &buf);
    ok(rc == ERROR_BAD_NETPATH, "bad path NetUserGetInfo got %lu\n", rc);
    rc = NetUserModalsGet(L"\\\\Ba  path", 0, &buf);
    ok(rc == ERROR_BAD_NETPATH, "bad path NetUserModalsGet got %lu\n", rc);
    rc = NetLocalGroupEnum(L"\\\\Ba  path", 0, &buf, MAX_PREFERRED_LENGTH, &read, &total, NULL);
    ok(rc == ERROR_BAD_NETPATH, "bad path NetLocalGroupEnum got %lu\n", rc);
    rc = NetGroupEnum(L"\\\\Ba  path", 0, &buf, MAX_PREFERRED_LENGTH, &read, &total, NULL);
    ok(rc == ERROR_BAD_NETPATH, "bad path NetGroupEnum got %lu\n", rc);
    rc = NetQueryDisplayInformation(L"\\\\Ba  path", 1, 0, 10, MAX_PREFERRED_LENGTH, &read, (PVOID *)&buf);
    ok(rc == ERROR_BAD_NETPATH, "bad path NetQueryDisplayInformation got %lu\n", rc);
}

static void test_user_lifecycle(void)
{
    static const DWORD valid_get_levels[] = { 0, 1, 2, 3, 4, 10, 11, 20, 23, 24 };
    USER_INFO_1 ui1;
    USER_INFO_2 ui2;
    USER_INFO_3 ui3;
    USER_INFO_4 ui4;
    USER_INFO_0 ui0_set;
    USER_INFO_1003 ui1003;
    USER_INFO_1007 ui1007;
    USER_INFO_1008 ui1008;
    USER_INFO_1011 ui1011;
    USER_INFO_1018 ui1018;
    LPBYTE buf = NULL;
    DWORD parm_err = 0, buf_sz = 0, i;
    NET_API_STATUS rc;

    /* Invalid add levels */
    memset(&ui1, 0, sizeof(ui1));
    ui1.usri1_name = (WCHAR *)L"sam_u1";
    ui1.usri1_password = (WCHAR *)L"Pass123!";
    ui1.usri1_priv = USER_PRIV_USER;
    ui1.usri1_flags = UF_SCRIPT;

    rc = NetUserAdd(NULL, 0, (LPBYTE)&ui1, &parm_err);
    ok(rc == ERROR_INVALID_LEVEL, "level 0 got %lu\n", rc);
    rc = NetUserAdd(NULL, 10, (LPBYTE)&ui1, &parm_err);
    ok(rc == ERROR_INVALID_LEVEL, "level 10 got %lu\n", rc);
    rc = NetUserAdd(NULL, 99, (LPBYTE)&ui1, &parm_err);
    ok(rc == ERROR_INVALID_LEVEL, "level 99 got %lu\n", rc);

    /* Multiple account type bits -> ERROR_INVALID_PARAMETER + parm_err == 8 */
    ui1.usri1_flags = UF_NORMAL_ACCOUNT | UF_WORKSTATION_TRUST_ACCOUNT;
    parm_err = 0;
    rc = NetUserAdd(NULL, 1, (LPBYTE)&ui1, &parm_err);
    ok(rc == ERROR_INVALID_PARAMETER, "multi acct flags got %lu\n", rc);
    ok(parm_err == USER_FLAGS_PARMNUM, "multi acct parm_err got %lu\n", parm_err);

    /* Forbidden flags -> ERROR_INVALID_PARAMETER + parm_err == 8 */
    ui1.usri1_flags = UF_NORMAL_ACCOUNT | 0x00000004;
    parm_err = 0;
    rc = NetUserAdd(NULL, 1, (LPBYTE)&ui1, &parm_err);
    ok(rc == ERROR_INVALID_PARAMETER, "forbidden flags got %lu\n", rc);
    ok(parm_err == USER_FLAGS_PARMNUM, "forbidden flags parm_err got %lu\n", parm_err);

    /* Add at level 1 */
    ui1.usri1_flags = UF_SCRIPT;
    ui1.usri1_comment = (WCHAR *)L"initial comment";
    ui1.usri1_home_dir = (WCHAR *)L"C:\\Users\\sam_u1";
    rc = NetUserAdd(NULL, 1, (LPBYTE)&ui1, &parm_err);
    ok(rc == NERR_Success, "NetUserAdd level 1 got %lu\n", rc);

    /* Duplicate user */
    rc = NetUserAdd(NULL, 1, (LPBYTE)&ui1, &parm_err);
    ok(rc == NERR_UserExists, "duplicate user got %lu\n", rc);

    /* Add at levels 2, 3, 4 */
    memset(&ui2, 0, sizeof(ui2));
    ui2.usri2_name = (WCHAR *)L"sam_u2";
    ui2.usri2_password = (WCHAR *)L"Pass123!";
    ui2.usri2_priv = USER_PRIV_USER;
    ui2.usri2_flags = UF_SCRIPT | UF_NORMAL_ACCOUNT;
    ui2.usri2_full_name = (WCHAR *)L"User Two";
    rc = NetUserAdd(NULL, 2, (LPBYTE)&ui2, &parm_err);
    ok(rc == NERR_Success, "NetUserAdd level 2 got %lu\n", rc);

    memset(&ui3, 0, sizeof(ui3));
    ui3.usri3_name = (WCHAR *)L"sam_u3";
    ui3.usri3_password = (WCHAR *)L"Pass123!";
    ui3.usri3_priv = USER_PRIV_USER;
    ui3.usri3_flags = UF_SCRIPT | UF_WORKSTATION_TRUST_ACCOUNT;
    ui3.usri3_profile = (WCHAR *)L"C:\\Profiles\\u3";
    rc = NetUserAdd(NULL, 3, (LPBYTE)&ui3, &parm_err);
    ok(rc == NERR_Success, "NetUserAdd level 3 got %lu\n", rc);

    memset(&ui4, 0, sizeof(ui4));
    ui4.usri4_name = (WCHAR *)L"sam_u4";
    ui4.usri4_password = (WCHAR *)L"Pass123!";
    ui4.usri4_priv = USER_PRIV_USER;
    ui4.usri4_flags = UF_SCRIPT | UF_NORMAL_ACCOUNT;
    ui4.usri4_home_dir_drive = (WCHAR *)L"H:";
    rc = NetUserAdd(NULL, 4, (LPBYTE)&ui4, &parm_err);
    ok(rc == NERR_Success, "NetUserAdd level 4 got %lu\n", rc);

    /* Query all supported NetUserGetInfo levels */
    for (i = 0; i < ARRAY_SIZE(valid_get_levels); i++)
    {
        DWORD lvl = valid_get_levels[i];
        buf = NULL;
        rc = NetUserGetInfo(NULL, L"sam_u1", lvl, &buf);
        ok(rc == NERR_Success && buf != NULL, "NetUserGetInfo level %lu got %lu\n", lvl, rc);
        if (rc == NERR_Success && buf)
        {
            rc = NetApiBufferSize(buf, &buf_sz);
            ok(rc == NERR_Success && buf_sz > 0, "NetApiBufferSize level %lu failed\n", lvl);
            if (lvl == 1)
            {
                USER_INFO_1 *p = (USER_INFO_1 *)buf;
                ok(p->usri1_password == NULL, "usri1_password must be NULL on get\n");
                ok(!wcscmp(p->usri1_comment, L"initial comment"), "comment mismatch\n");
                ok((p->usri1_flags & UF_NORMAL_ACCOUNT) != 0, "default UF_NORMAL_ACCOUNT missing\n");
            }
            else if (lvl == 4)
            {
                USER_INFO_4 *p = (USER_INFO_4 *)buf;
                ok(p->usri4_user_sid != NULL && IsValidSid(p->usri4_user_sid), "level 4 invalid SID\n");
                ok((BYTE *)p->usri4_user_sid >= buf &&
                   (BYTE *)p->usri4_user_sid + GetLengthSid(p->usri4_user_sid) <= buf + buf_sz,
                   "level 4 SID not packed inside buffer\n");
            }
            else if (lvl == 23)
            {
                USER_INFO_23 *p = (USER_INFO_23 *)buf;
                ok(p->usri23_user_sid != NULL && IsValidSid(p->usri23_user_sid), "level 23 invalid SID\n");
                ok((BYTE *)p->usri23_user_sid >= buf &&
                   (BYTE *)p->usri23_user_sid + GetLengthSid(p->usri23_user_sid) <= buf + buf_sz,
                   "level 23 SID not packed inside buffer\n");
            }
            else if (lvl == 24)
            {
                USER_INFO_24 *p = (USER_INFO_24 *)buf;
                ok(p->usri24_internet_identity == FALSE, "level 24 internet_identity expected FALSE\n");
                ok(p->usri24_user_sid != NULL && IsValidSid(p->usri24_user_sid), "level 24 invalid SID\n");
                ok((BYTE *)p->usri24_user_sid >= buf &&
                   (BYTE *)p->usri24_user_sid + GetLengthSid(p->usri24_user_sid) <= buf + buf_sz,
                   "level 24 SID not packed inside buffer\n");
            }
            NetApiBufferFree(buf);
        }
    }

    /* Unsupported GetInfo levels */
    rc = NetUserGetInfo(NULL, L"sam_u1", 5, &buf);
    ok(rc == ERROR_INVALID_LEVEL, "level 5 got %lu\n", rc);
    rc = NetUserGetInfo(NULL, L"sam_u1", 99, &buf);
    ok(rc == ERROR_INVALID_LEVEL, "level 99 got %lu\n", rc);

    /* NetUserSetInfo mutations */
    ui1007.usri1007_comment = (WCHAR *)L"updated comment";
    rc = NetUserSetInfo(NULL, L"sam_u1", 1007, (LPBYTE)&ui1007, &parm_err);
    ok(rc == NERR_Success, "set 1007 got %lu\n", rc);

    ui1011.usri1011_full_name = (WCHAR *)L"Sam User One";
    rc = NetUserSetInfo(NULL, L"sam_u1", 1011, (LPBYTE)&ui1011, &parm_err);
    ok(rc == NERR_Success, "set 1011 got %lu\n", rc);

    ui1008.usri1008_flags = UF_SCRIPT | UF_NORMAL_ACCOUNT | UF_DONT_EXPIRE_PASSWD;
    rc = NetUserSetInfo(NULL, L"sam_u1", 1008, (LPBYTE)&ui1008, &parm_err);
    ok(rc == NERR_Success, "set 1008 got %lu\n", rc);

    ui1003.usri1003_password = (WCHAR *)L"NewPass456!";
    rc = NetUserSetInfo(NULL, L"sam_u1", 1003, (LPBYTE)&ui1003, &parm_err);
    ok(rc == NERR_Success, "set 1003 got %lu\n", rc);

    ui1018.usri1018_max_storage = 1024;
    parm_err = 0;
    rc = NetUserSetInfo(NULL, L"sam_u1", 1018, (LPBYTE)&ui1018, &parm_err);
    ok(rc == ERROR_INVALID_PARAMETER, "set 1018 invalid got %lu\n", rc);
    ok(parm_err == USER_MAX_STORAGE_PARMNUM, "set 1018 parm_err got %lu\n", parm_err);

    /* Unknown level in NetUserSetInfo */
    parm_err = 0;
    rc = NetUserSetInfo(NULL, L"sam_u1", 99, (LPBYTE)&ui1007, &parm_err);
    ok(rc == ERROR_INVALID_PARAMETER || rc == ERROR_INVALID_LEVEL, "set 99 got %lu\n", rc);
    if (rc == ERROR_INVALID_PARAMETER)
        ok(parm_err == PARM_ERROR_UNKNOWN, "set 99 parm_err got 0x%lx\n", parm_err);

    /* Rename via level 0 */
    ui0_set.usri0_name = (WCHAR *)L"sam_u1_renamed";
    rc = NetUserSetInfo(NULL, L"sam_u1", 0, (LPBYTE)&ui0_set, &parm_err);
    ok(rc == NERR_Success, "rename level 0 got %lu\n", rc);

    rc = NetUserGetInfo(NULL, L"sam_u1", 0, &buf);
    ok(rc == NERR_UserNotFound, "old name still found: %lu\n", rc);

    rc = NetUserGetInfo(NULL, L"sam_u1_renamed", 10, &buf);
    ok(rc == NERR_Success, "renamed user getinfo 10 got %lu\n", rc);
    if (rc == NERR_Success)
    {
        USER_INFO_10 *p10 = (USER_INFO_10 *)buf;
        ok(!wcscmp(p10->usri10_comment, L"updated comment"), "comment not persisted\n");
        ok(!wcscmp(p10->usri10_full_name, L"Sam User One"), "full_name not persisted\n");
        NetApiBufferFree(buf);
    }

    /* NetUserChangePassword */
    rc = NetUserChangePassword(NULL, L"sam_u1_renamed", NULL, L"abc");
    ok(rc == ERROR_INVALID_PARAMETER, "NULL oldpw got %lu\n", rc);
    rc = NetUserChangePassword(NULL, L"sam_u1_renamed", L"abc", NULL);
    ok(rc == ERROR_INVALID_PARAMETER, "NULL newpw got %lu\n", rc);
    {
        WCHAR longpw[65];
        for (i = 0; i < 64; i++) longpw[i] = 'A';
        longpw[64] = 0;
        rc = NetUserChangePassword(NULL, L"sam_u1_renamed", L"NewPass456!", longpw);
        ok(rc == ERROR_PASSWORD_RESTRICTION, "64-char newpw got %lu\n", rc);
    }
    rc = NetUserChangePassword(NULL, L"sam_u1_renamed", L"WrongOld", L"Better789!");
    ok(rc == ERROR_INVALID_PASSWORD, "wrong oldpw got %lu\n", rc);
    rc = NetUserChangePassword(NULL, L"sam_u1_renamed", L"NewPass456!", L"Better789!");
    ok(rc == NERR_Success, "valid password change got %lu\n", rc);
    rc = NetUserChangePassword(NULL, L"sam_u1_renamed", L"Better789!", L"FinalPass!");
    ok(rc == NERR_Success, "second password change got %lu\n", rc);

    /* Cleanup users */
    ok(NetUserDel(NULL, L"sam_u1_renamed") == NERR_Success, "del u1 failed\n");
    ok(NetUserDel(NULL, L"sam_u1_renamed") == NERR_UserNotFound, "second del u1 should fail\n");
    ok(NetUserDel(NULL, L"sam_u2") == NERR_Success, "del u2 failed\n");
    ok(NetUserDel(NULL, L"sam_u3") == NERR_Success, "del u3 failed\n");
    ok(NetUserDel(NULL, L"sam_u4") == NERR_Success, "del u4 failed\n");
}

static void test_internet_identity(void)
{
    LPBYTE buf = NULL;
    NET_API_STATUS rc;

    if (!pNetUserGetInternetIdentityInfo) return;

    rc = pNetUserGetInternetIdentityInfo(NULL, L"Administrator", 2, &buf);
    ok(rc == ERROR_INVALID_LEVEL, "level 2 got %lu\n", rc);

    rc = pNetUserGetInternetIdentityInfo(NULL, NULL, 0, &buf);
    ok(rc == NERR_BadUsername, "NULL username got %lu\n", rc);

    rc = pNetUserGetInternetIdentityInfo(NULL, L"Administrator", 0, NULL);
    ok(rc == ERROR_INVALID_PARAMETER, "NULL bufptr got %lu\n", rc);

    rc = pNetUserGetInternetIdentityInfo(L"\\\\remote-host", L"Administrator", 0, &buf);
    ok(rc == ERROR_BAD_NETPATH, "remote server got %lu\n", rc);

    rc = pNetUserGetInternetIdentityInfo(NULL, L"Administrator", 0, &buf);
    ok(rc == NERR_Success && buf != NULL, "level 0 got %lu\n", rc);
    if (rc == NERR_Success && buf)
    {
        USER_INFO_24 *p = (USER_INFO_24 *)buf;
        ok(p->usri24_internet_identity == FALSE, "expected FALSE\n");
        ok(p->usri24_user_sid != NULL && IsValidSid(p->usri24_user_sid), "invalid SID\n");
        NetApiBufferFree(buf);
    }

    buf = NULL;
    rc = pNetUserGetInternetIdentityInfo(NULL, L"Administrator", 1, &buf);
    ok(rc == NERR_Success && buf != NULL, "level 1 got %lu\n", rc);
    if (rc == NERR_Success && buf)
    {
        ok(buf[0] == 0, "expected 0, got %u\n", buf[0]);
        NetApiBufferFree(buf);
    }
}

static void test_user_enum_and_pagination(void)
{
    static const DWORD valid_levels[] = { 0, 1, 2, 3, 10, 11, 20 };
    static const DWORD invalid_levels[] = { 4, 23, 24 };
    USER_INFO_1 ui1;
    LPBYTE buf = NULL;
    DWORD read = 0, total = 0, resume = 0, seen = 0, i;
    NET_API_STATUS rc;

    /* Add a workstation trust account to test filtering */
    memset(&ui1, 0, sizeof(ui1));
    ui1.usri1_name = (WCHAR *)L"wks_acct$";
    ui1.usri1_password = (WCHAR *)L"MachinePass1!";
    ui1.usri1_priv = USER_PRIV_USER;
    ui1.usri1_flags = UF_SCRIPT | UF_WORKSTATION_TRUST_ACCOUNT;
    ok(NetUserAdd(NULL, 1, (LPBYTE)&ui1, NULL) == NERR_Success, "add wks_acct$ failed\n");

    for (i = 0; i < ARRAY_SIZE(valid_levels); i++)
    {
        rc = NetUserEnum(NULL, valid_levels[i], 0, &buf, MAX_PREFERRED_LENGTH, &read, &total, NULL);
        ok(rc == NERR_Success && read > 0 && read == total,
           "NetUserEnum level %lu got %lu (read=%lu total=%lu)\n", valid_levels[i], rc, read, total);
        NetApiBufferFree(buf);
    }

    for (i = 0; i < ARRAY_SIZE(invalid_levels); i++)
    {
        rc = NetUserEnum(NULL, invalid_levels[i], 0, &buf, MAX_PREFERRED_LENGTH, &read, &total, NULL);
        ok(rc == ERROR_INVALID_LEVEL, "NetUserEnum invalid level %lu got %lu\n", invalid_levels[i], rc);
    }

    /* Filter test */
    rc = NetUserEnum(NULL, 0, FILTER_WORKSTATION_TRUST_ACCOUNT, &buf, MAX_PREFERRED_LENGTH, &read, &total, NULL);
    ok(rc == NERR_Success && read == 1 && total == 1, "wks filter got %lu read=%lu\n", rc, read);
    NetApiBufferFree(buf);

    /* prefmaxlen = 1 -> NERR_BufTooSmall */
    rc = NetUserEnum(NULL, 0, 0, &buf, 1, &read, &total, NULL);
    ok(rc == NERR_BufTooSmall && buf == NULL && read == 0 && total >= 3,
       "prefmaxlen=1 got %lu read=%lu total=%lu\n", rc, read, total);

    /* Pagination loop with small prefmaxlen */
    resume = 0;
    seen = 0;
    do
    {
        buf = NULL;
        rc = NetUserEnum(NULL, 0, 0, &buf, 48, &read, &total, &resume);
        ok(rc == NERR_Success || rc == ERROR_MORE_DATA, "paged enum got %lu\n", rc);
        ok(read >= 1 && buf != NULL, "paged enum read=%lu buf=%p\n", read, buf);
        seen += read;
        NetApiBufferFree(buf);
    } while (rc == ERROR_MORE_DATA);
    ok(resume == 0, "resume handle should reset to 0, got %lu\n", resume);
    ok(seen >= 3, "expected >=3 total users, got %lu\n", seen);

    ok(NetUserDel(NULL, L"wks_acct$") == NERR_Success, "del wks_acct$ failed\n");
}

static void test_user_modals(void)
{
    LPBYTE buf = NULL;
    USER_MODALS_INFO_0 orig0;
    USER_MODALS_INFO_3 orig3, set3;
    USER_MODALS_INFO_1001 set1001;
    USER_MODALS_INFO_1006 set1006;
    DWORD parm_err = 0;
    NET_API_STATUS rc;

    rc = NetUserModalsGet(NULL, 0, &buf);
    ok(rc == NERR_Success && buf != NULL, "modals 0 got %lu\n", rc);
    orig0 = *(USER_MODALS_INFO_0 *)buf;
    NetApiBufferFree(buf);

    rc = NetUserModalsGet(NULL, 1, &buf);
    ok(rc == NERR_Success && buf != NULL, "modals 1 got %lu\n", rc);
    ok(((USER_MODALS_INFO_1 *)buf)->usrmod1_role == UAS_ROLE_PRIMARY, "expected PRIMARY role\n");
    NetApiBufferFree(buf);

    rc = NetUserModalsGet(NULL, 2, &buf);
    ok(rc == NERR_Success && buf != NULL, "modals 2 got %lu\n", rc);
    ok(IsValidSid(((USER_MODALS_INFO_2 *)buf)->usrmod2_domain_id), "invalid domain sid\n");
    NetApiBufferFree(buf);

    rc = NetUserModalsGet(NULL, 3, &buf);
    ok(rc == NERR_Success && buf != NULL, "modals 3 got %lu\n", rc);
    orig3 = *(USER_MODALS_INFO_3 *)buf;
    NetApiBufferFree(buf);

    rc = NetUserModalsGet(NULL, 4, &buf);
    ok(rc == ERROR_INVALID_LEVEL, "modals 4 got %lu\n", rc);

    /* Update min_passwd_len via level 1001 */
    set1001.usrmod1001_min_passwd_len = 6;
    rc = NetUserModalsSet(NULL, 1001, (LPBYTE)&set1001, &parm_err);
    ok(rc == NERR_Success, "set 1001 got %lu\n", rc);
    rc = NetUserModalsGet(NULL, 0, &buf);
    ok(rc == NERR_Success && ((USER_MODALS_INFO_0 *)buf)->usrmod0_min_passwd_len == 6,
       "min_passwd_len not updated\n");
    NetApiBufferFree(buf);

    /* Update lockout via level 3 */
    set3.usrmod3_lockout_duration = 600;
    set3.usrmod3_lockout_observation_window = 300;
    set3.usrmod3_lockout_threshold = 5;
    rc = NetUserModalsSet(NULL, 3, (LPBYTE)&set3, &parm_err);
    ok(rc == NERR_Success, "set 3 got %lu\n", rc);
    rc = NetUserModalsGet(NULL, 3, &buf);
    ok(rc == NERR_Success && ((USER_MODALS_INFO_3 *)buf)->usrmod3_lockout_threshold == 5,
       "lockout_threshold not updated\n");
    NetApiBufferFree(buf);

    /* Invalid role = 1 -> ERROR_INVALID_PARAMETER + parm_err == 6 */
    set1006.usrmod1006_role = 1;
    parm_err = 0;
    rc = NetUserModalsSet(NULL, 1006, (LPBYTE)&set1006, &parm_err);
    ok(rc == ERROR_INVALID_PARAMETER, "set role=1 got %lu\n", rc);
    ok(parm_err == MODALS_ROLE_PARMNUM, "set role=1 parm_err got %lu\n", parm_err);

    /* Restore defaults */
    ok(NetUserModalsSet(NULL, 0, (LPBYTE)&orig0, NULL) == NERR_Success, "restore modals 0 failed\n");
    ok(NetUserModalsSet(NULL, 3, (LPBYTE)&orig3, NULL) == NERR_Success, "restore modals 3 failed\n");
}

static void test_groups(void)
{
    static const WCHAR *reserved[] = { L"users", L"guests", L"admins", L"local" };
    GROUP_INFO_0 gi0;
    GROUP_INFO_1 gi1;
    GROUP_INFO_1002 gi1002;
    GROUP_INFO_1005 gi1005;
    GROUP_USERS_INFO_0 gui0;
    USER_INFO_1 ui1;
    LPBYTE buf = NULL;
    DWORD read = 0, total = 0, i;
    NET_API_STATUS rc;

    /* Reserved names -> NERR_SpeGroupOp */
    for (i = 0; i < ARRAY_SIZE(reserved); i++)
    {
        gi0.grpi0_name = (WCHAR *)reserved[i];
        rc = NetGroupAdd(NULL, 0, (LPBYTE)&gi0, NULL);
        ok(rc == NERR_SpeGroupOp, "reserved group %s got %lu\n", wine_dbgstr_w(reserved[i]), rc);
    }

    /* Add custom group */
    gi1.grpi1_name = (WCHAR *)L"SamTestGroup";
    gi1.grpi1_comment = (WCHAR *)L"Group Comment";
    rc = NetGroupAdd(NULL, 1, (LPBYTE)&gi1, NULL);
    ok(rc == NERR_Success, "NetGroupAdd got %lu\n", rc);

    rc = NetGroupAdd(NULL, 1, (LPBYTE)&gi1, NULL);
    ok(rc == NERR_GroupExists, "duplicate NetGroupAdd got %lu\n", rc);

    /* GetInfo levels 0..3 */
    for (i = 0; i <= 3; i++)
    {
        buf = NULL;
        rc = NetGroupGetInfo(NULL, L"SamTestGroup", i, &buf);
        ok(rc == NERR_Success && buf != NULL, "NetGroupGetInfo level %lu got %lu\n", i, rc);
        if (i == 3 && buf)
            ok(IsValidSid(((GROUP_INFO_3 *)buf)->grpi3_group_sid), "group level 3 invalid sid\n");
        NetApiBufferFree(buf);
    }

    /* SetInfo 1002 & 1005 */
    gi1002.grpi1002_comment = (WCHAR *)L"Updated Group Comment";
    ok(NetGroupSetInfo(NULL, L"SamTestGroup", 1002, (LPBYTE)&gi1002, NULL) == NERR_Success, "set 1002 failed\n");
    gi1005.grpi1005_attributes = SE_GROUP_MANDATORY | SE_GROUP_ENABLED;
    ok(NetGroupSetInfo(NULL, L"SamTestGroup", 1005, (LPBYTE)&gi1005, NULL) == NERR_Success, "set 1005 failed\n");

    /* Enum levels 0..2 valid, level 3 invalid */
    for (i = 0; i <= 2; i++)
    {
        rc = NetGroupEnum(NULL, i, &buf, MAX_PREFERRED_LENGTH, &read, &total, NULL);
        ok(rc == NERR_Success && read >= 2, "NetGroupEnum level %lu got %lu read=%lu\n", i, rc, read);
        NetApiBufferFree(buf);
    }
    rc = NetGroupEnum(NULL, 3, &buf, MAX_PREFERRED_LENGTH, &read, &total, NULL);
    ok(rc == ERROR_INVALID_LEVEL, "NetGroupEnum level 3 got %lu\n", rc);

    /* User membership round-trip */
    memset(&ui1, 0, sizeof(ui1));
    ui1.usri1_name = (WCHAR *)L"sam_grp_user";
    ui1.usri1_password = (WCHAR *)L"Pass123!";
    ui1.usri1_priv = USER_PRIV_USER;
    ui1.usri1_flags = UF_SCRIPT;
    ok(NetUserAdd(NULL, 1, (LPBYTE)&ui1, NULL) == NERR_Success, "add user failed\n");

    ok(NetGroupAddUser(NULL, L"SamTestGroup", L"sam_grp_user") == NERR_Success, "AddUser failed\n");
    ok(NetGroupAddUser(NULL, L"SamTestGroup", L"sam_grp_user") == NERR_UserInGroup, "dup AddUser failed\n");

    rc = NetGroupGetUsers(NULL, L"SamTestGroup", 1, &buf, MAX_PREFERRED_LENGTH, &read, &total, NULL);
    ok(rc == NERR_Success && read == 1, "GetUsers got %lu read=%lu\n", rc, read);
    NetApiBufferFree(buf);

    rc = NetUserGetGroups(NULL, L"sam_grp_user", 1, &buf, MAX_PREFERRED_LENGTH, &read, &total);
    ok(rc == NERR_Success && read == 2, "NetUserGetGroups got %lu read=%lu\n", rc, read);
    NetApiBufferFree(buf);

    ok(NetGroupDelUser(NULL, L"SamTestGroup", L"sam_grp_user") == NERR_Success, "DelUser failed\n");
    ok(NetGroupDelUser(NULL, L"SamTestGroup", L"sam_grp_user") == NERR_UserNotInGroup, "dup DelUser failed\n");

    /* SetUsers & UserSetGroups */
    gui0.grui0_name = (WCHAR *)L"sam_grp_user";
    ok(NetGroupSetUsers(NULL, L"SamTestGroup", 0, (LPBYTE)&gui0, 1) == NERR_Success, "SetUsers failed\n");
    gui0.grui0_name = (WCHAR *)L"None";
    ok(NetUserSetGroups(NULL, L"sam_grp_user", 0, (LPBYTE)&gui0, 1) == NERR_Success, "UserSetGroups failed\n");

    ok(NetUserDel(NULL, L"sam_grp_user") == NERR_Success, "del user failed\n");
    ok(NetGroupDel(NULL, L"SamTestGroup") == NERR_Success, "del group failed\n");
    ok(NetGroupDel(NULL, L"SamTestGroup") == NERR_GroupNotFound, "second del group failed\n");
}

static void test_localgroups(void)
{
    LOCALGROUP_INFO_1 lgi1;
    LOCALGROUP_INFO_1002 lgi1002;
    LOCALGROUP_MEMBERS_INFO_3 m3[2];
    USER_INFO_1 ui1;
    USER_INFO_4 *ui4 = NULL;
    GROUP_INFO_1 gi1;
    LPBYTE buf = NULL;
    DWORD read = 0, total = 0, i;
    NET_API_STATUS rc;

    lgi1.lgrpi1_name = (WCHAR *)L"SamLocalGrp";
    lgi1.lgrpi1_comment = (WCHAR *)L"Local comment";
    ok(NetLocalGroupAdd(NULL, 1, (LPBYTE)&lgi1, NULL) == NERR_Success, "LocalGroupAdd failed\n");
    ok(NetLocalGroupAdd(NULL, 1, (LPBYTE)&lgi1, NULL) == ERROR_ALIAS_EXISTS, "dup LocalGroupAdd failed\n");

    /* GetInfo 0, 1, 1002 */
    rc = NetLocalGroupGetInfo(NULL, L"SamLocalGrp", 0, &buf);
    ok(rc == NERR_Success, "lg get 0 got %lu\n", rc);
    NetApiBufferFree(buf);
    rc = NetLocalGroupGetInfo(NULL, L"SamLocalGrp", 1, &buf);
    ok(rc == NERR_Success, "lg get 1 got %lu\n", rc);
    NetApiBufferFree(buf);
    rc = NetLocalGroupGetInfo(NULL, L"SamLocalGrp", 1002, &buf);
    ok(rc == NERR_Success, "lg get 1002 got %lu\n", rc);
    NetApiBufferFree(buf);

    /* SetInfo 1002 */
    lgi1002.lgrpi1002_comment = (WCHAR *)L"Updated local comment";
    ok(NetLocalGroupSetInfo(NULL, L"SamLocalGrp", 1002, (LPBYTE)&lgi1002, NULL) == NERR_Success, "lg set 1002 failed\n");

    /* Enum 0, 1 */
    rc = NetLocalGroupEnum(NULL, 1, &buf, MAX_PREFERRED_LENGTH, &read, &total, NULL);
    ok(rc == NERR_Success && read >= 7, "lg enum got %lu read=%lu\n", rc, read);
    NetApiBufferFree(buf);

    /* Add test user + global group for direct & indirect localgroup tests */
    memset(&ui1, 0, sizeof(ui1));
    ui1.usri1_name = (WCHAR *)L"sam_lg_user";
    ui1.usri1_password = (WCHAR *)L"Pass123!";
    ui1.usri1_priv = USER_PRIV_USER;
    ui1.usri1_flags = UF_SCRIPT;
    ok(NetUserAdd(NULL, 1, (LPBYTE)&ui1, NULL) == NERR_Success, "add lg user failed\n");
    ok(NetUserGetInfo(NULL, L"sam_lg_user", 4, (LPBYTE *)&ui4) == NERR_Success, "get ui4 failed\n");

    /* Invalid member add levels 1, 2 -> ERROR_INVALID_LEVEL */
    ok(NetLocalGroupAddMembers(NULL, L"SamLocalGrp", 1, (LPBYTE)m3, 1) == ERROR_INVALID_LEVEL, "level 1 should fail\n");
    ok(NetLocalGroupAddMembers(NULL, L"SamLocalGrp", 2, (LPBYTE)m3, 1) == ERROR_INVALID_LEVEL, "level 2 should fail\n");

    /* AddMember by SID */
    ok(NetLocalGroupAddMember(NULL, L"SamLocalGrp", ui4->usri4_user_sid) == NERR_Success, "AddMember failed\n");
    ok(NetLocalGroupAddMember(NULL, L"SamLocalGrp", ui4->usri4_user_sid) == ERROR_MEMBER_IN_ALIAS, "dup AddMember failed\n");

    /* GetMembers levels 0..3 */
    for (i = 0; i <= 3; i++)
    {
        buf = NULL;
        rc = NetLocalGroupGetMembers(NULL, L"SamLocalGrp", i, &buf, MAX_PREFERRED_LENGTH, &read, &total, NULL);
        ok(rc == NERR_Success && read == 1, "GetMembers level %lu got %lu read=%lu\n", i, rc, read);
        NetApiBufferFree(buf);
    }

    /* Atomic rollback on unknown member in SetMembers */
    m3[0].lgrmi3_domainandname = (WCHAR *)L"Administrator";
    m3[1].lgrmi3_domainandname = (WCHAR *)L"NoSuchUserXYZ999";
    rc = NetLocalGroupSetMembers(NULL, L"SamLocalGrp", 3, (LPBYTE)m3, 2);
    ok(rc == ERROR_NO_SUCH_MEMBER, "SetMembers unknown got %lu\n", rc);

    /* Verify original member is still intact after rollback */
    rc = NetLocalGroupGetMembers(NULL, L"SamLocalGrp", 1, &buf, MAX_PREFERRED_LENGTH, &read, &total, NULL);
    ok(rc == NERR_Success && read == 1 && !wcscmp(((LOCALGROUP_MEMBERS_INFO_1 *)buf)->lgrmi1_name, L"sam_lg_user"),
       "atomic rollback failed\n");
    NetApiBufferFree(buf);

    /* NetUserGetLocalGroups with direct & LG_INCLUDE_INDIRECT */
    rc = NetUserGetLocalGroups(NULL, L"sam_lg_user", 0, 2, &buf, MAX_PREFERRED_LENGTH, &read, &total);
    ok(rc == ERROR_INVALID_PARAMETER, "invalid flags=2 got %lu\n", rc);

    rc = NetUserGetLocalGroups(NULL, L"sam_lg_user", 0, 0, &buf, MAX_PREFERRED_LENGTH, &read, &total);
    ok(rc == NERR_Success && read == 1, "direct GetLocalGroups got %lu read=%lu\n", rc, read);
    NetApiBufferFree(buf);

    /* Remove direct membership, add indirect via global group */
    ok(NetLocalGroupDelMember(NULL, L"SamLocalGrp", ui4->usri4_user_sid) == NERR_Success, "DelMember failed\n");
    ok(NetLocalGroupDelMember(NULL, L"SamLocalGrp", ui4->usri4_user_sid) == ERROR_MEMBER_NOT_IN_ALIAS, "dup DelMember failed\n");

    gi1.grpi1_name = (WCHAR *)L"SamIndirectGrp";
    gi1.grpi1_comment = (WCHAR *)L"";
    ok(NetGroupAdd(NULL, 1, (LPBYTE)&gi1, NULL) == NERR_Success, "add indirect grp failed\n");
    ok(NetGroupAddUser(NULL, L"SamIndirectGrp", L"sam_lg_user") == NERR_Success, "add user to indirect grp failed\n");
    m3[0].lgrmi3_domainandname = (WCHAR *)L"SamIndirectGrp";
    ok(NetLocalGroupAddMembers(NULL, L"SamLocalGrp", 3, (LPBYTE)m3, 1) == NERR_Success, "add grp to lg failed\n");

    rc = NetUserGetLocalGroups(NULL, L"sam_lg_user", 0, 0, &buf, MAX_PREFERRED_LENGTH, &read, &total);
    ok(rc == NERR_Success && read == 0, "direct only should be 0, got %lu\n", read);
    NetApiBufferFree(buf);

    rc = NetUserGetLocalGroups(NULL, L"sam_lg_user", 0, LG_INCLUDE_INDIRECT, &buf, MAX_PREFERRED_LENGTH, &read, &total);
    ok(rc == NERR_Success && read == 1, "indirect should be 1, got %lu\n", read);
    NetApiBufferFree(buf);

    NetApiBufferFree(ui4);
    ok(NetLocalGroupDel(NULL, L"SamLocalGrp") == NERR_Success, "LocalGroupDel failed\n");
    ok(NetGroupDel(NULL, L"SamIndirectGrp") == NERR_Success, "GroupDel failed\n");
    ok(NetUserDel(NULL, L"sam_lg_user") == NERR_Success, "UserDel failed\n");
}

static void test_display_information(void)
{
    PVOID buf = NULL;
    DWORD count = 0, idx = 0, i;
    NET_API_STATUS rc;

    rc = NetQueryDisplayInformation(NULL, 0, 0, 10, MAX_PREFERRED_LENGTH, &count, &buf);
    ok(rc == ERROR_INVALID_LEVEL, "level 0 got %lu\n", rc);
    rc = NetQueryDisplayInformation(NULL, 4, 0, 10, MAX_PREFERRED_LENGTH, &count, &buf);
    ok(rc == ERROR_INVALID_LEVEL, "level 4 got %lu\n", rc);

    rc = NetGetDisplayInformationIndex(NULL, 0, L"A", &idx);
    ok(rc == ERROR_INVALID_LEVEL, "index level 0 got %lu\n", rc);
    rc = NetGetDisplayInformationIndex(NULL, 4, L"A", &idx);
    ok(rc == ERROR_INVALID_LEVEL, "index level 4 got %lu\n", rc);

    /* Level 1 sorted users + prefix lookup */
    rc = NetQueryDisplayInformation(NULL, 1, 0, 100, MAX_PREFERRED_LENGTH, &count, &buf);
    ok(rc == NERR_Success && count >= 2, "display level 1 got %lu count=%lu\n", rc, count);
    if (rc == NERR_Success && buf)
    {
        NET_DISPLAY_USER *u = buf;
        for (i = 1; i < count; i++)
            ok(wcsicmp(u[i - 1].usri1_name, u[i].usri1_name) <= 0, "level 1 not sorted\n");

        rc = NetGetDisplayInformationIndex(NULL, 1, u[1].usri1_name, &idx);
        ok(rc == NERR_Success && idx == 1, "index lookup expected 1, got %lu (rc=%lu)\n", idx, rc);
        NetApiBufferFree(buf);
    }

    /* Level 2 machines (may be 0) */
    rc = NetQueryDisplayInformation(NULL, 2, 0, 100, MAX_PREFERRED_LENGTH, &count, &buf);
    ok(rc == NERR_Success, "display level 2 got %lu\n", rc);
    NetApiBufferFree(buf);

    /* Level 3 global groups */
    rc = NetQueryDisplayInformation(NULL, 3, 0, 100, MAX_PREFERRED_LENGTH, &count, &buf);
    ok(rc == NERR_Success && count >= 1, "display level 3 got %lu count=%lu\n", rc, count);
    NetApiBufferFree(buf);
}

static void test_validate_password_policy(void)
{
    NET_VALIDATE_AUTHENTICATION_INPUT_ARG auth_in;
    NET_VALIDATE_PASSWORD_CHANGE_INPUT_ARG chg_in;
    NET_VALIDATE_PASSWORD_RESET_INPUT_ARG rst_in;
    LPVOID out = NULL;
    NET_API_STATUS rc;

    rc = NetValidatePasswordPolicy(NULL, (LPVOID)1, NetValidateAuthentication, &auth_in, &out);
    ok(rc == ERROR_INVALID_PARAMETER, "non-NULL qualifier got %lu\n", rc);
    rc = NetValidatePasswordPolicy(NULL, NULL, NetValidateAuthentication, NULL, &out);
    ok(rc == ERROR_INVALID_PARAMETER, "NULL input got %lu\n", rc);
    rc = NetValidatePasswordPolicy(NULL, NULL, NetValidateAuthentication, &auth_in, NULL);
    ok(rc == ERROR_INVALID_PARAMETER, "NULL output got %lu\n", rc);
    rc = NetValidatePasswordPolicy(NULL, NULL, (NET_VALIDATE_PASSWORD_TYPE)0, &auth_in, &out);
    ok(rc == ERROR_INVALID_PARAMETER, "type 0 got %lu\n", rc);
    rc = NetValidatePasswordPolicy(NULL, NULL, (NET_VALIDATE_PASSWORD_TYPE)4, &auth_in, &out);
    ok(rc == ERROR_INVALID_PARAMETER, "type 4 got %lu\n", rc);

    /* Authentication */
    memset(&auth_in, 0, sizeof(auth_in));
    auth_in.PasswordMatched = TRUE;
    rc = NetValidatePasswordPolicy(NULL, NULL, NetValidateAuthentication, &auth_in, &out);
    ok(rc == NERR_Success && out != NULL, "auth got %lu\n", rc);
    ok(((NET_VALIDATE_OUTPUT_ARG *)out)->ValidationStatus == NERR_Success, "auth status got %lu\n",
       ((NET_VALIDATE_OUTPUT_ARG *)out)->ValidationStatus);
    rc = NetValidatePasswordPolicyFree(&out);
    ok(rc == NERR_Success && out == NULL, "free auth got %lu\n", rc);

    /* PasswordChange */
    memset(&chg_in, 0, sizeof(chg_in));
    chg_in.ClearPassword = (WCHAR *)L"StrongP@ss123";
    chg_in.PasswordMatch = TRUE;
    rc = NetValidatePasswordPolicy(NULL, NULL, NetValidatePasswordChange, &chg_in, &out);
    ok(rc == NERR_Success && out != NULL, "change got %lu\n", rc);
    ok(((NET_VALIDATE_OUTPUT_ARG *)out)->ValidationStatus == NERR_Success, "change status got %lu\n",
       ((NET_VALIDATE_OUTPUT_ARG *)out)->ValidationStatus);
    rc = NetValidatePasswordPolicyFree(&out);
    ok(rc == NERR_Success && out == NULL, "free change got %lu\n", rc);

    /* PasswordReset */
    memset(&rst_in, 0, sizeof(rst_in));
    rst_in.ClearPassword = (WCHAR *)L"ResetP@ss123";
    rc = NetValidatePasswordPolicy(NULL, NULL, NetValidatePasswordReset, &rst_in, &out);
    ok(rc == NERR_Success && out != NULL, "reset got %lu\n", rc);
    ok(((NET_VALIDATE_OUTPUT_ARG *)out)->ValidationStatus == NERR_Success, "reset status got %lu\n",
       ((NET_VALIDATE_OUTPUT_ARG *)out)->ValidationStatus);
    rc = NetValidatePasswordPolicyFree(&out);
    ok(rc == NERR_Success && out == NULL, "free reset got %lu\n", rc);

    /* Free(NULL) -> NERR_Success */
    rc = NetValidatePasswordPolicyFree(NULL);
    ok(rc == NERR_Success, "Free(NULL) got %lu\n", rc);
}

START_TEST(samcli)
{
    test_exports_and_forwarding();
    test_server_name_validation();
    test_user_lifecycle();
    test_internet_identity();
    test_user_enum_and_pagination();
    test_user_modals();
    test_groups();
    test_localgroups();
    test_display_information();
    test_validate_password_policy();
}
