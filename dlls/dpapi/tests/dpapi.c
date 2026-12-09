/*
 * Conformance test suite for dpapi.dll
 *
 * Copyright (C) 2026 Kombucha Contributors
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

#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winerror.h"
#include "wincrypt.h"
#include "dpapi.h"
#include "wine/test.h"

static void bytes_to_hex(const BYTE *src, DWORD len, char *dst)
{
    static const char hex[] = "0123456789abcdef";
    DWORD i;
    for (i = 0; i < len; i++)
    {
        dst[i * 2]     = hex[(src[i] >> 4) & 0xf];
        dst[i * 2 + 1] = hex[src[i] & 0xf];
    }
    dst[len * 2] = 0;
}

static DWORD hex_to_bytes(const char *src, BYTE *dst, DWORD max_len)
{
    DWORD len = strlen(src) / 2, i;
    if (len > max_len) len = max_len;
    for (i = 0; i < len; i++)
    {
        unsigned int v = 0;
        sscanf(src + i * 2, "%2x", &v);
        dst[i] = (BYTE)v;
    }
    return len;
}

/* DP-01: Exports by name & ordinal 1..7 + crypt32 forwarding */
static void test_exports(void)
{
    static const struct
    {
        WORD ordinal;
        const char *name;
    } exports[] =
    {
        { 1, "CryptProtectDataNoUI" },
        { 2, "CryptProtectMemory" },
        { 3, "CryptResetMachineCredentials" },
        { 4, "CryptUnprotectDataNoUI" },
        { 5, "CryptUnprotectMemory" },
        { 6, "CryptUpdateProtectedState" },
        { 7, "iCryptIdentifyProtection" },
    };
    HMODULE hdpapi, hcrypt32;
    FARPROC p_by_name, p_by_ord, p_c32;
    unsigned int i;

    hdpapi = LoadLibraryA("dpapi.dll");
    ok(hdpapi != NULL, "LoadLibrary(dpapi.dll) failed: %lu\n", GetLastError());
    hcrypt32 = LoadLibraryA("crypt32.dll");
    ok(hcrypt32 != NULL, "LoadLibrary(crypt32.dll) failed: %lu\n", GetLastError());
    if (!hdpapi || !hcrypt32) return;

    for (i = 0; i < ARRAY_SIZE(exports); i++)
    {
        p_by_name = GetProcAddress(hdpapi, exports[i].name);
        p_by_ord = GetProcAddress(hdpapi, MAKEINTRESOURCEA(exports[i].ordinal));
        ok(p_by_name != NULL, "missing export %s\n", exports[i].name);
        ok(p_by_ord != NULL, "missing ordinal %u\n", exports[i].ordinal);
        ok(p_by_name == p_by_ord, "ordinal %u (%p) != name %s (%p)\n",
           exports[i].ordinal, p_by_ord, exports[i].name, p_by_name);
    }

    /* Forwarders from crypt32.dll -> dpapi.dll */
    p_c32 = GetProcAddress(hcrypt32, "CryptProtectMemory");
    p_by_name = GetProcAddress(hdpapi, "CryptProtectMemory");
    ok(p_c32 == p_by_name, "crypt32!CryptProtectMemory (%p) != dpapi (%p)\n", p_c32, p_by_name);

    p_c32 = GetProcAddress(hcrypt32, "CryptUnprotectMemory");
    p_by_name = GetProcAddress(hdpapi, "CryptUnprotectMemory");
    ok(p_c32 == p_by_name, "crypt32!CryptUnprotectMemory (%p) != dpapi (%p)\n", p_c32, p_by_name);

    p_c32 = GetProcAddress(hcrypt32, "CryptUpdateProtectedState");
    p_by_name = GetProcAddress(hdpapi, "CryptUpdateProtectedState");
    ok(p_c32 == p_by_name, "crypt32!CryptUpdateProtectedState (%p) != dpapi (%p)\n", p_c32, p_by_name);

    FreeLibrary(hcrypt32);
    FreeLibrary(hdpapi);
}

/* DP-02..DP-09: CryptProtectDataNoUI & CryptUnprotectDataNoUI */
static void test_protect_data_noui(void)
{
    static const BYTE secret[] = "DPAPI NoUI super secret payload 0123456789";
    static const BYTE entropy1_bytes[] = "Entropy-One";
    static const BYTE entropy2_bytes[] = "Entropy-Two";
    static const BYTE pass1[] = "Optional-Password-1";
    static const BYTE pass2[] = "Optional-Password-2";
    DATA_BLOB in, out, plain, ent1, ent2, empty_in, empty_ent;
    LPWSTR descr;
    BOOL ret;
    DWORD err;

    in.cbData = sizeof(secret);
    in.pbData = (BYTE *)secret;
    ent1.cbData = sizeof(entropy1_bytes);
    ent1.pbData = (BYTE *)entropy1_bytes;
    ent2.cbData = sizeof(entropy2_bytes);
    ent2.pbData = (BYTE *)entropy2_bytes;

    /* DP-02: Invalid pointers */
    out.cbData = 0x1234;
    out.pbData = (BYTE *)0xdeadbeef;
    SetLastError(0x11111111);
    ret = CryptProtectDataNoUI(NULL, L"desc", NULL, NULL, NULL, 0, NULL, 0, &out);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "got ret=%d err=%lu\n", ret, GetLastError());

    empty_in.cbData = 10;
    empty_in.pbData = NULL;
    SetLastError(0x11111111);
    ret = CryptProtectDataNoUI(&empty_in, L"desc", NULL, NULL, NULL, 0, NULL, 0, &out);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "got ret=%d err=%lu\n", ret, GetLastError());

    SetLastError(0x11111111);
    ret = CryptProtectDataNoUI(&in, L"desc", NULL, NULL, NULL, 0, NULL, 0, NULL);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "got ret=%d err=%lu\n", ret, GetLastError());

    /* DP-03: Invalid flags */
    out.cbData = 99;
    out.pbData = (BYTE *)0xdeadbeef;
    ret = CryptProtectDataNoUI(&in, L"desc", NULL, NULL, NULL, 0x20000000, NULL, 0, &out);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "0x20000000: ret=%d err=%lu\n", ret, GetLastError());
    ok(out.cbData == 0 && out.pbData == NULL, "out not zeroed\n");

    out.cbData = 99;
    out.pbData = (BYTE *)0xdeadbeef;
    ret = CryptProtectDataNoUI(&in, L"desc", NULL, NULL, NULL,
                               CRYPTPROTECT_CRED_SYNC | CRYPTPROTECT_LOCAL_MACHINE, NULL, 0, &out);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "CRED_SYNC|LM: ret=%d err=%lu\n", ret, GetLastError());
    ok(out.cbData == 0 && out.pbData == NULL, "out not zeroed\n");

    out.cbData = 99;
    out.pbData = (BYTE *)0xdeadbeef;
    ret = CryptProtectDataNoUI(&in, L"desc", NULL, NULL, NULL,
                               CRYPTPROTECT_CRED_REGENERATE | CRYPTPROTECT_LOCAL_MACHINE, NULL, 0, &out);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "CRED_REGEN|LM: ret=%d err=%lu\n", ret, GetLastError());
    ok(out.cbData == 0 && out.pbData == NULL, "out not zeroed\n");

    /* DP-04: Basic round-trip + LastError preservation on ProtectNoUI vs clearing on UnprotectNoUI */
    SetLastError(0x13572468);
    ret = CryptProtectDataNoUI(&in, L"Test Description", NULL, NULL, NULL, 0, NULL, 0, &out);
    err = GetLastError();
    ok(ret, "CryptProtectDataNoUI failed: %lu\n", err);
    ok(err == 0x13572468, "CryptProtectDataNoUI clobbered LastError: %#lx\n", err);
    ok(out.cbData > sizeof(secret) && out.pbData != NULL, "bad out blob\n");

    descr = (LPWSTR)0xdeadbeef;
    SetLastError(0x13572468);
    ret = CryptUnprotectDataNoUI(&out, &descr, NULL, NULL, NULL, 0, NULL, 0, &plain);
    err = GetLastError();
    ok(ret, "CryptUnprotectDataNoUI failed: %lu\n", err);
    ok(err == ERROR_SUCCESS, "CryptUnprotectDataNoUI LastError=%lu, expected 0\n", err);
    ok(plain.cbData == sizeof(secret) && !memcmp(plain.pbData, secret, sizeof(secret)), "payload mismatch\n");
    ok(descr != NULL && !wcscmp(descr, L"Test Description"), "descr mismatch\n");
    LocalFree(plain.pbData);
    LocalFree(descr);

    /* DP-09: CRYPTPROTECT_VERIFY_PROTECTION on modern blob */
    SetLastError(0x13572468);
    ret = CryptUnprotectDataNoUI(&out, NULL, NULL, NULL, NULL,
                                 CRYPTPROTECT_VERIFY_PROTECTION, NULL, 0, &plain);
    err = GetLastError();
    ok(ret && err == ERROR_SUCCESS, "VERIFY_PROTECTION modern: ret=%d err=%lu\n", ret, err);
    LocalFree(plain.pbData);
    LocalFree(out.pbData);

    /* DP-04b: NULL description -> allocated L"" */
    ret = CryptProtectDataNoUI(&in, NULL, NULL, NULL, NULL, 0, NULL, 0, &out);
    ok(ret, "NULL descr protect failed: %lu\n", GetLastError());
    descr = NULL;
    ret = CryptUnprotectDataNoUI(&out, &descr, NULL, NULL, NULL, 0, NULL, 0, &plain);
    ok(ret, "NULL descr unprotect failed: %lu\n", GetLastError());
    ok(descr != NULL && descr[0] == 0, "expected allocated empty string descr\n");
    LocalFree(descr);
    LocalFree(plain.pbData);
    LocalFree(out.pbData);

    /* DP-04c: Empty payload (cbData == 0, pbData != NULL) */
    empty_in.cbData = 0;
    empty_in.pbData = (BYTE *)"";
    ret = CryptProtectDataNoUI(&empty_in, L"empty", NULL, NULL, NULL, 0, NULL, 0, &out);
    ok(ret, "empty payload protect failed: %lu\n", GetLastError());
    ret = CryptUnprotectDataNoUI(&out, NULL, NULL, NULL, NULL, 0, NULL, 0, &plain);
    ok(ret, "empty payload unprotect failed: %lu\n", GetLastError());
    ok(plain.cbData == 0 && plain.pbData != NULL, "expected cbData=0 non-NULL pbData\n");
    LocalFree(plain.pbData);
    LocalFree(out.pbData);

    /* DP-05: Optional entropy matching, missing, zero-length, and mismatched */
    ret = CryptProtectDataNoUI(&in, L"ent", &ent1, NULL, NULL, 0, NULL, 0, &out);
    ok(ret, "entropy protect failed: %lu\n", GetLastError());

    descr = (LPWSTR)0xdeadbeef;
    plain.cbData = 99;
    plain.pbData = (BYTE *)0xdeadbeef;
    ret = CryptUnprotectDataNoUI(&out, &descr, NULL, NULL, NULL, 0, NULL, 0, &plain);
    ok(!ret && GetLastError() == ERROR_INVALID_DATA, "missing entropy: ret=%d err=%lu\n", ret, GetLastError());
    ok(plain.cbData == 0 && plain.pbData == NULL && descr == NULL, "outputs not cleared on failure\n");

    ret = CryptUnprotectDataNoUI(&out, &descr, &ent2, NULL, NULL, 0, NULL, 0, &plain);
    ok(!ret && GetLastError() == ERROR_INVALID_DATA, "wrong entropy: ret=%d err=%lu\n", ret, GetLastError());

    ret = CryptUnprotectDataNoUI(&out, &descr, &ent1, NULL, NULL, 0, NULL, 0, &plain);
    ok(ret && plain.cbData == sizeof(secret) && !memcmp(plain.pbData, secret, sizeof(secret)),
       "matching entropy failed: %lu\n", GetLastError());
    LocalFree(descr);
    LocalFree(plain.pbData);
    LocalFree(out.pbData);

    /* Zero-length entropy treated same as NULL */
    empty_ent.cbData = 0;
    empty_ent.pbData = (BYTE *)"unused";
    ret = CryptProtectDataNoUI(&in, NULL, &empty_ent, NULL, NULL, 0, NULL, 0, &out);
    ok(ret, "zero-len entropy protect failed\n");
    ret = CryptUnprotectDataNoUI(&out, NULL, NULL, NULL, NULL, 0, NULL, 0, &plain);
    ok(ret && plain.cbData == sizeof(secret), "zero-len entropy unprotect with NULL failed\n");
    LocalFree(plain.pbData);
    LocalFree(out.pbData);

    /* DP-06: pbOptionalPassword + cbOptionalPassword (9-param ABI!) alone & combined with entropy */
    ret = CryptProtectDataNoUI(&in, L"pw", NULL, NULL, NULL, 0, pass1, sizeof(pass1), &out);
    ok(ret, "password protect failed: %lu\n", GetLastError());

    ret = CryptUnprotectDataNoUI(&out, NULL, NULL, NULL, NULL, 0, NULL, 0, &plain);
    ok(!ret && GetLastError() == ERROR_INVALID_DATA, "missing password: ret=%d err=%lu\n", ret, GetLastError());

    ret = CryptUnprotectDataNoUI(&out, NULL, NULL, NULL, NULL, 0, pass2, sizeof(pass2), &plain);
    ok(!ret && GetLastError() == ERROR_INVALID_DATA, "wrong password: ret=%d err=%lu\n", ret, GetLastError());

    ret = CryptUnprotectDataNoUI(&out, NULL, NULL, NULL, NULL, 0, pass1, sizeof(pass1), &plain);
    ok(ret && plain.cbData == sizeof(secret) && !memcmp(plain.pbData, secret, sizeof(secret)),
       "matching password failed: %lu\n", GetLastError());
    LocalFree(plain.pbData);
    LocalFree(out.pbData);

    /* Combined entropy + password (and boundary separation) */
    {
        DATA_BLOB e_ab = { 2, (BYTE *)"ab" }, e_a = { 1, (BYTE *)"a" };
        ret = CryptProtectDataNoUI(&in, NULL, &e_ab, NULL, NULL, 0, (const BYTE *)"cd", 2, &out);
        ok(ret, "combined protect failed\n");
        ret = CryptUnprotectDataNoUI(&out, NULL, &e_a, NULL, NULL, 0, (const BYTE *)"bcd", 3, &plain);
        ok(!ret && GetLastError() == ERROR_INVALID_DATA, "entropy/password boundary collision!\n");
        ret = CryptUnprotectDataNoUI(&out, NULL, &e_ab, NULL, NULL, 0, (const BYTE *)"cd", 2, &plain);
        ok(ret && plain.cbData == sizeof(secret), "combined unprotect failed\n");
        LocalFree(plain.pbData);
        LocalFree(out.pbData);
    }

    /* DP-07: CRYPTPROTECT_LOCAL_MACHINE (unprotect succeeds with dwFlags=0 AND dwFlags=0x04) */
    ret = CryptProtectDataNoUI(&in, L"machine", NULL, NULL, NULL,
                               CRYPTPROTECT_LOCAL_MACHINE, NULL, 0, &out);
    ok(ret, "LOCAL_MACHINE protect failed: %lu\n", GetLastError());
    ret = CryptUnprotectDataNoUI(&out, NULL, NULL, NULL, NULL, 0, NULL, 0, &plain);
    ok(ret && plain.cbData == sizeof(secret) && !memcmp(plain.pbData, secret, sizeof(secret)),
       "LOCAL_MACHINE unprotect with flags=0 failed: %lu\n", GetLastError());
    LocalFree(plain.pbData);
    ret = CryptUnprotectDataNoUI(&out, NULL, NULL, NULL, NULL,
                                 CRYPTPROTECT_LOCAL_MACHINE, NULL, 0, &plain);
    ok(ret && plain.cbData == sizeof(secret) && !memcmp(plain.pbData, secret, sizeof(secret)),
       "LOCAL_MACHINE unprotect with flags=0x04 failed: %lu\n", GetLastError());
    LocalFree(plain.pbData);
    LocalFree(out.pbData);

    /* Prompt-required blob rejected when CRYPTPROTECT_UI_FORBIDDEN is passed on unprotect */
    {
        CRYPTPROTECT_PROMPTSTRUCT ps;
        memset(&ps, 0, sizeof(ps));
        ps.cbSize = sizeof(ps);
        ps.dwPromptFlags = 1;
        ret = CryptProtectDataNoUI(&in, L"prompt", NULL, NULL, &ps, 0, NULL, 0, &out);
        ok(ret, "prompt protect failed: %lu\n", GetLastError());
        ret = CryptUnprotectDataNoUI(&out, NULL, NULL, NULL, NULL,
                                     CRYPTPROTECT_UI_FORBIDDEN, NULL, 0, &plain);
        ok(!ret && GetLastError() == ERROR_PASSWORD_RESTRICTION,
           "expected ERROR_PASSWORD_RESTRICTION, got ret=%d err=%lu\n", ret, GetLastError());
        ret = CryptUnprotectDataNoUI(&out, NULL, NULL, NULL, NULL, 0, NULL, 0, &plain);
        ok(ret && plain.cbData == sizeof(secret), "prompt unprotect without UI_FORBIDDEN failed\n");
        LocalFree(plain.pbData);
        LocalFree(out.pbData);
    }

    /* Cross-DLL interop: crypt32!CryptProtectData <-> dpapi!CryptUnprotectDataNoUI */
    {
        DATA_BLOB c32_out = { 0, NULL };
        SetLastError(0xdeadbeef);
        ret = CryptProtectData(&in, L"from-crypt32", &ent1, NULL, NULL, 0, &c32_out);
        ok(ret && GetLastError() == ERROR_SUCCESS,
           "CryptProtectData failed or did not set ERROR_SUCCESS: ret=%d err=%lu\n", ret, GetLastError());
        descr = NULL;
        ret = CryptUnprotectDataNoUI(&c32_out, &descr, &ent1, NULL, NULL, 0, NULL, 0, &plain);
        ok(ret && plain.cbData == sizeof(secret) && !memcmp(plain.pbData, secret, sizeof(secret)),
           "dpapi failed to unprotect crypt32 blob: %lu\n", GetLastError());
        ok(descr && !wcscmp(descr, L"from-crypt32"), "crypt32 descr mismatch\n");
        LocalFree(descr);
        LocalFree(plain.pbData);
        LocalFree(c32_out.pbData);

        ret = CryptProtectDataNoUI(&in, L"from-dpapi", &ent1, NULL, NULL, 0, NULL, 0, &out);
        ok(ret, "dpapi protect failed\n");
        descr = NULL;
        ret = CryptUnprotectData(&out, &descr, &ent1, NULL, NULL, 0, &plain);
        ok(ret && plain.cbData == sizeof(secret) && !memcmp(plain.pbData, secret, sizeof(secret)),
           "crypt32 failed to unprotect dpapi blob: %lu\n", GetLastError());
        ok(descr && !wcscmp(descr, L"from-dpapi"), "dpapi descr mismatch\n");
        LocalFree(descr);
        LocalFree(plain.pbData);
        LocalFree(out.pbData);
    }

    /* DP-08: Truncation, invalid versions/GUID, ciphertext & HMAC tampering */
    ret = CryptProtectDataNoUI(&in, L"tamper", NULL, NULL, NULL, 0, NULL, 0, &out);
    ok(ret, "tamper base protect failed\n");
    if (ret)
    {
        static const DWORD trunc_lens[] = { 0, 19, 20, 47 };
        BYTE *corrupt;
        unsigned int i;

        for (i = 0; i < ARRAY_SIZE(trunc_lens); i++)
        {
            DATA_BLOB tb = { trunc_lens[i], out.pbData };
            descr = (LPWSTR)0xdeadbeef;
            plain.pbData = (BYTE *)0xdeadbeef;
            ret = CryptUnprotectDataNoUI(&tb, &descr, NULL, NULL, NULL, 0, NULL, 0, &plain);
            ok(!ret && GetLastError() == ERROR_INVALID_DATA,
               "trunc %lu: ret=%d err=%lu\n", trunc_lens[i], ret, GetLastError());
            ok(plain.pbData == NULL && descr == NULL, "trunc %lu: outputs not cleared\n", trunc_lens[i]);
        }

        corrupt = HeapAlloc(GetProcessHeap(), 0, out.cbData);
        ok(corrupt != NULL, "alloc failed\n");
        if (corrupt)
        {
            DATA_BLOB cb = { out.cbData, corrupt };

            /* Wrong outer version 0 and 2 */
            memcpy(corrupt, out.pbData, out.cbData);
            corrupt[0] = 0;
            ret = CryptUnprotectDataNoUI(&cb, NULL, NULL, NULL, NULL, 0, NULL, 0, &plain);
            ok(!ret && GetLastError() == ERROR_INVALID_DATA, "ver 0: ret=%d err=%lu\n", ret, GetLastError());

            corrupt[0] = 2;
            ret = CryptUnprotectDataNoUI(&cb, NULL, NULL, NULL, NULL, 0, NULL, 0, &plain);
            ok(!ret && GetLastError() == ERROR_INVALID_DATA, "ver 2: ret=%d err=%lu\n", ret, GetLastError());

            /* Wrong provider GUID */
            memcpy(corrupt, out.pbData, out.cbData);
            corrupt[4] ^= 0xff;
            ret = CryptUnprotectDataNoUI(&cb, NULL, NULL, NULL, NULL, 0, NULL, 0, &plain);
            ok(!ret && GetLastError() == ERROR_INVALID_DATA, "bad guid: ret=%d err=%lu\n", ret, GetLastError());

            /* Flipped HMAC bit (last byte) */
            memcpy(corrupt, out.pbData, out.cbData);
            corrupt[out.cbData - 1] ^= 0x01;
            ret = CryptUnprotectDataNoUI(&cb, NULL, NULL, NULL, NULL, 0, NULL, 0, &plain);
            ok(!ret && GetLastError() == ERROR_INVALID_DATA, "bad hmac: ret=%d err=%lu\n", ret, GetLastError());

            /* Flipped ciphertext bit (just before cbSign + 64B sign) */
            memcpy(corrupt, out.pbData, out.cbData);
            corrupt[out.cbData - 70] ^= 0x80;
            ret = CryptUnprotectDataNoUI(&cb, NULL, NULL, NULL, NULL, 0, NULL, 0, &plain);
            ok(!ret && GetLastError() == ERROR_INVALID_DATA, "bad cipher: ret=%d err=%lu\n", ret, GetLastError());

            /* Invalid unprotect flag 0x20000000 */
            memcpy(corrupt, out.pbData, out.cbData);
            ret = CryptUnprotectDataNoUI(&cb, NULL, NULL, NULL, NULL, 0x20000000, NULL, 0, &plain);
            ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER, "bad flag: ret=%d err=%lu\n", ret, GetLastError());

            HeapFree(GetProcessHeap(), 0, corrupt);
        }
        LocalFree(out.pbData);
    }
}

/* DP-10..DP-13: CryptProtectMemory & CryptUnprotectMemory */
static void test_protect_memory(void)
{
    static const DWORD valid_scopes[] =
    {
        CRYPTPROTECTMEMORY_SAME_PROCESS,
        CRYPTPROTECTMEMORY_CROSS_PROCESS,
        CRYPTPROTECTMEMORY_SAME_LOGON,
        CRYPTPROTECTMEMORY_FOR_SYSTEM,
    };
    static const DWORD valid_sizes[] = { 16, 32, 64 };
    static const DWORD invalid_flags[] = { 3, 5, 0x10, 0xffffffff };
    static const DWORD invalid_sizes[] = { 1, 15, 17, 31 };
    BYTE orig[64], buf[64], enc[64];
    unsigned int i, j;
    BOOL ret;
    DWORD err;

    for (i = 0; i < sizeof(orig); i++)
        orig[i] = (BYTE)(0x20 + i);

    /* DP-10: Valid scopes & sizes */
    for (i = 0; i < ARRAY_SIZE(valid_scopes); i++)
    {
        for (j = 0; j < ARRAY_SIZE(valid_sizes); j++)
        {
            DWORD sz = valid_sizes[j];
            memcpy(buf, orig, sz);
            SetLastError(0x24681357);
            ret = CryptProtectMemory(buf, sz, valid_scopes[i]);
            err = GetLastError();
            ok(ret, "scope %lu size %lu protect failed: %lu\n", valid_scopes[i], sz, err);
            ok(err == 0x24681357, "scope %lu size %lu protect clobbered LastError: %#lx\n",
               valid_scopes[i], sz, err);
            ok(memcmp(buf, orig, sz) != 0, "scope %lu size %lu ciphertext == plaintext!\n",
               valid_scopes[i], sz);

            SetLastError(0x76543210);
            ret = CryptUnprotectMemory(buf, sz, valid_scopes[i]);
            err = GetLastError();
            ok(ret, "scope %lu size %lu unprotect failed: %lu\n", valid_scopes[i], sz, err);
            ok(err == 0x76543210, "scope %lu size %lu unprotect clobbered LastError: %#lx\n",
               valid_scopes[i], sz, err);
            ok(!memcmp(buf, orig, sz), "scope %lu size %lu round-trip mismatch\n",
               valid_scopes[i], sz);
        }
    }

    /* DP-11: Cross-scope mismatch */
    memcpy(enc, orig, 32);
    ret = CryptProtectMemory(enc, 32, CRYPTPROTECTMEMORY_SAME_PROCESS);
    ok(ret, "protect SAME_PROCESS failed\n");
    memcpy(buf, enc, 32);
    ret = CryptUnprotectMemory(buf, 32, CRYPTPROTECTMEMORY_CROSS_PROCESS);
    ok(ret, "unprotect CROSS_PROCESS call returned %d\n", ret);
    ok(memcmp(buf, orig, 32) != 0, "SAME_PROCESS decrypted with CROSS_PROCESS!\n");

    memcpy(enc, orig, 32);
    ret = CryptProtectMemory(enc, 32, CRYPTPROTECTMEMORY_CROSS_PROCESS);
    ok(ret, "protect CROSS_PROCESS failed\n");
    memcpy(buf, enc, 32);
    ret = CryptUnprotectMemory(buf, 32, CRYPTPROTECTMEMORY_SAME_LOGON);
    ok(ret, "unprotect SAME_LOGON call returned %d\n", ret);
    ok(memcmp(buf, orig, 32) != 0, "CROSS_PROCESS decrypted with SAME_LOGON!\n");

    memcpy(enc, orig, 32);
    ret = CryptProtectMemory(enc, 32, CRYPTPROTECTMEMORY_SAME_LOGON);
    ok(ret, "protect SAME_LOGON failed\n");
    memcpy(buf, enc, 32);
    ret = CryptUnprotectMemory(buf, 32, CRYPTPROTECTMEMORY_FOR_SYSTEM);
    ok(ret, "unprotect FOR_SYSTEM call returned %d\n", ret);
    ok(memcmp(buf, orig, 32) != 0, "SAME_LOGON decrypted with FOR_SYSTEM!\n");

    /* DP-12: Invalid flags */
    for (i = 0; i < ARRAY_SIZE(invalid_flags); i++)
    {
        memcpy(buf, orig, 32);
        ret = CryptProtectMemory(buf, 32, invalid_flags[i]);
        ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER,
           "invalid flag %#lx protect: ret=%d err=%lu\n", invalid_flags[i], ret, GetLastError());
        ok(!memcmp(buf, orig, 32), "buffer modified on invalid protect flag %#lx\n", invalid_flags[i]);

        ret = CryptUnprotectMemory(buf, 32, invalid_flags[i]);
        ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER,
           "invalid flag %#lx unprotect: ret=%d err=%lu\n", invalid_flags[i], ret, GetLastError());
        ok(!memcmp(buf, orig, 32), "buffer modified on invalid unprotect flag %#lx\n", invalid_flags[i]);
    }

    /* DP-13: Unaligned sizes, 0-byte no-op, and NULL pointer with cbDataIn > 0 */
    for (i = 0; i < ARRAY_SIZE(invalid_sizes); i++)
    {
        DWORD sz = invalid_sizes[i];
        memcpy(buf, orig, sz);
        ret = CryptProtectMemory(buf, sz, CRYPTPROTECTMEMORY_SAME_PROCESS);
        ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER,
           "unaligned %lu protect: ret=%d err=%lu\n", sz, ret, GetLastError());
        ok(!memcmp(buf, orig, sz), "buffer modified on unaligned %lu\n", sz);

        ret = CryptUnprotectMemory(buf, sz, CRYPTPROTECTMEMORY_SAME_PROCESS);
        ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER,
           "unaligned %lu unprotect: ret=%d err=%lu\n", sz, ret, GetLastError());
    }

    SetLastError(0x55555555);
    ret = CryptProtectMemory(buf, 0, CRYPTPROTECTMEMORY_SAME_PROCESS);
    ok(ret && GetLastError() == 0x55555555, "cbData=0 protect: ret=%d err=%#lx\n", ret, GetLastError());
    ret = CryptUnprotectMemory(buf, 0, CRYPTPROTECTMEMORY_SAME_PROCESS);
    ok(ret && GetLastError() == 0x55555555, "cbData=0 unprotect: ret=%d err=%#lx\n", ret, GetLastError());

    ret = CryptProtectMemory(NULL, 16, CRYPTPROTECTMEMORY_SAME_PROCESS);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER,
       "NULL ptr protect: ret=%d err=%lu\n", ret, GetLastError());
    ret = CryptUnprotectMemory(NULL, 16, CRYPTPROTECTMEMORY_SAME_PROCESS);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER,
       "NULL ptr unprotect: ret=%d err=%lu\n", ret, GetLastError());
}

/* DP-15: CryptUpdateProtectedState */
static void test_update_protected_state(void)
{
    /* Well-known Everyone SID: S-1-1-0 */
    BYTE valid_sid[12] = { 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 };
    BYTE invalid_sid[12] = { 99, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 };
    DWORD succ = 0xdeadbeef, fail = 0xdeadbeef;
    BOOL ret;

    ret = CryptUpdateProtectedState(NULL, NULL, 0, &succ, &fail);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER,
       "both NULL: ret=%d err=%lu\n", ret, GetLastError());

    ret = CryptUpdateProtectedState(invalid_sid, NULL, 0, &succ, &fail);
    ok(!ret && GetLastError() == ERROR_INVALID_PARAMETER,
       "invalid SID: ret=%d err=%lu\n", ret, GetLastError());

    SetLastError(0x12345678);
    ret = CryptUpdateProtectedState(valid_sid, NULL, 0, &succ, &fail);
    ok(ret && GetLastError() == ERROR_SUCCESS,
       "valid SID: ret=%d err=%lu\n", ret, GetLastError());
    ok(succ == 0 && fail == 0, "expected counters 0/0, got %lu/%lu\n", succ, fail);

    succ = 0x11;
    fail = 0x22;
    ret = CryptUpdateProtectedState(NULL, L"oldpassword", 0, &succ, &fail);
    ok(ret && GetLastError() == ERROR_SUCCESS,
       "valid password: ret=%d err=%lu\n", ret, GetLastError());
    ok(succ == 0 && fail == 0, "expected counters 0/0, got %lu/%lu\n", succ, fail);
}

/* DP-16: CryptResetMachineCredentials */
static void test_reset_machine_credentials(void)
{
    DWORD ret;

    ret = CryptResetMachineCredentials(CRYPTPROTECT_RESET_NO_SAM_ROTATION);
    ok(ret == ERROR_SUCCESS, "CryptResetMachineCredentials(1) returned %lu\n", ret);

    ret = CryptResetMachineCredentials(0);
    ok(ret == ERROR_SUCCESS, "CryptResetMachineCredentials(0) returned %lu\n", ret);
}

/* DP-17: iCryptIdentifyProtection */
static void test_identify_protection(void)
{
    static const BYTE payload[] = "identify-me";
    DATA_BLOB in = { sizeof(payload), (BYTE *)payload }, out = { 0, NULL };
    ALG_ID alg_crypt = 0, alg_hash = 0;
    DWORD ret;

    ok(CryptProtectDataNoUI(&in, L"id-test", NULL, NULL, NULL, 0, NULL, 0, &out),
       "CryptProtectDataNoUI failed\n");

    /* Type 1: Real DPAPI blob */
    ret = iCryptIdentifyProtection(DPAPI_BLOB_TYPE_DATA, out.pbData, out.cbData, &alg_crypt, &alg_hash);
    ok(ret == ERROR_SUCCESS, "type 1 failed: %lu\n", ret);
    ok(alg_crypt == CALG_AES_256, "expected CALG_AES_256, got %#x\n", alg_crypt);
    ok(alg_hash == CALG_SHA_512, "expected CALG_SHA_512, got %#x\n", alg_hash);

    /* Type 1 with NULL outputs */
    ret = iCryptIdentifyProtection(DPAPI_BLOB_TYPE_DATA, out.pbData, out.cbData, NULL, NULL);
    ok(ret == ERROR_SUCCESS, "type 1 NULL outs failed: %lu\n", ret);

    /* Type 1 malformed / truncated */
    ret = iCryptIdentifyProtection(DPAPI_BLOB_TYPE_DATA, NULL, out.cbData, &alg_crypt, &alg_hash);
    ok(ret == ERROR_INVALID_DATA, "type 1 NULL blob returned %lu\n", ret);
    ret = iCryptIdentifyProtection(DPAPI_BLOB_TYPE_DATA, out.pbData, 50, &alg_crypt, &alg_hash);
    ok(ret == ERROR_INVALID_DATA, "type 1 short blob returned %lu\n", ret);

    /* Type 2: Synthetic v1 and v2 MasterKey containers */
    {
        BYTE mk[0xa0];
        DWORD v;

        memset(mk, 0, sizeof(mk));
        v = 2;    memcpy(mk + 0x00, &v, 4); /* outer version */
        v = 0x20; memcpy(mk + 0x60, &v, 4); /* masterkey payload len */
        v = 1;    memcpy(mk + 0x80, &v, 4); /* inner version 1 */
        alg_crypt = 0; alg_hash = 0;
        ret = iCryptIdentifyProtection(DPAPI_BLOB_TYPE_MASTERKEY, mk, sizeof(mk), &alg_crypt, &alg_hash);
        ok(ret == ERROR_SUCCESS, "type 2 v1 failed: %lu\n", ret);
        ok(alg_crypt == CALG_RC4 && alg_hash == CALG_SHA1,
           "type 2 v1 got crypt=%#x hash=%#x\n", alg_crypt, alg_hash);

        v = 2; memcpy(mk + 0x80, &v, 4); /* inner version 2 */
        v = CALG_SHA_512; memcpy(mk + 0x98, &v, 4);
        v = CALG_AES_256; memcpy(mk + 0x9c, &v, 4);
        alg_crypt = 0; alg_hash = 0;
        ret = iCryptIdentifyProtection(DPAPI_BLOB_TYPE_MASTERKEY, mk, sizeof(mk), &alg_crypt, &alg_hash);
        ok(ret == ERROR_SUCCESS, "type 2 v2 failed: %lu\n", ret);
        ok(alg_crypt == CALG_AES_256 && alg_hash == CALG_SHA_512,
           "type 2 v2 got crypt=%#x hash=%#x\n", alg_crypt, alg_hash);

        ret = iCryptIdentifyProtection(DPAPI_BLOB_TYPE_MASTERKEY, mk, 0x7f, &alg_crypt, &alg_hash);
        ok(ret == ERROR_INVALID_DATA, "type 2 short returned %lu\n", ret);
    }

    /* Type 3: Synthetic CAPI KeyBlob wrapping our DPAPI blob */
    {
        DWORD total = 0x28 + out.cbData;
        BYTE *capi = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, total);
        ok(capi != NULL, "alloc failed\n");
        if (capi)
        {
            memcpy(capi + 0x10, &out.cbData, 4); /* cbSigPriv */
            memcpy(capi + 0x28, out.pbData, out.cbData);
            alg_crypt = 0; alg_hash = 0;
            ret = iCryptIdentifyProtection(DPAPI_BLOB_TYPE_CAPI_KEY, capi, total, &alg_crypt, &alg_hash);
            ok(ret == ERROR_SUCCESS, "type 3 failed: %lu\n", ret);
            ok(alg_crypt == CALG_AES_256 && alg_hash == CALG_SHA_512,
               "type 3 got crypt=%#x hash=%#x\n", alg_crypt, alg_hash);
            HeapFree(GetProcessHeap(), 0, capi);
        }
    }

    /* Type 4: Synthetic 'MIB1' wrapper */
    {
        DWORD total = 0x44 + out.cbData;
        BYTE *mib = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, total);
        ok(mib != NULL, "alloc failed\n");
        if (mib)
        {
            memcpy(mib, "MIB1", 4);
            memcpy(mib + 0x44, out.pbData, out.cbData);
            alg_crypt = 0; alg_hash = 0;
            ret = iCryptIdentifyProtection(DPAPI_BLOB_TYPE_CREDMAN, mib, total, &alg_crypt, &alg_hash);
            ok(ret == ERROR_SUCCESS, "type 4 failed: %lu\n", ret);
            ok(alg_crypt == CALG_AES_256 && alg_hash == CALG_SHA_512,
               "type 4 got crypt=%#x hash=%#x\n", alg_crypt, alg_hash);

            mib[0] = 'X';
            ret = iCryptIdentifyProtection(DPAPI_BLOB_TYPE_CREDMAN, mib, total, &alg_crypt, &alg_hash);
            ok(ret == ERROR_INVALID_DATA, "type 4 bad magic returned %lu\n", ret);
            HeapFree(GetProcessHeap(), 0, mib);
        }
    }

    /* Unsupported blob types */
    ret = iCryptIdentifyProtection(0, out.pbData, out.cbData, &alg_crypt, &alg_hash);
    ok(ret == ERROR_NOT_SUPPORTED, "type 0 returned %lu\n", ret);
    ret = iCryptIdentifyProtection(5, out.pbData, out.cbData, &alg_crypt, &alg_hash);
    ok(ret == ERROR_NOT_SUPPORTED, "type 5 returned %lu\n", ret);

    LocalFree(out.pbData);
}

/* DP-14: Cross-process CryptProtectMemory isolation + Cross-process DPAPI blob decrypt */
static const BYTE cross_proc_plain[32] = "CrossProcessMemorySecretBlock32!";

static void run_child_check(const char *same_hex, const char *cross_hex, const char *blob_hex)
{
    BYTE buf[32], blob_bytes[1024];
    DATA_BLOB in, out = { 0, NULL };
    DWORD blob_len;
    BOOL ret;

    hex_to_bytes(same_hex, buf, sizeof(buf));
    ret = CryptUnprotectMemory(buf, sizeof(buf), CRYPTPROTECTMEMORY_SAME_PROCESS);
    ok(ret, "child unprotect SAME_PROCESS failed: %lu\n", GetLastError());
    ok(memcmp(buf, cross_proc_plain, sizeof(buf)) != 0,
       "child unexpectedly decrypted parent SAME_PROCESS buffer!\n");

    hex_to_bytes(cross_hex, buf, sizeof(buf));
    ret = CryptUnprotectMemory(buf, sizeof(buf), CRYPTPROTECTMEMORY_CROSS_PROCESS);
    ok(ret, "child unprotect CROSS_PROCESS failed: %lu\n", GetLastError());
    ok(!memcmp(buf, cross_proc_plain, sizeof(buf)),
       "child failed to decrypt parent CROSS_PROCESS buffer!\n");

    blob_len = hex_to_bytes(blob_hex, blob_bytes, sizeof(blob_bytes));
    in.cbData = blob_len;
    in.pbData = blob_bytes;
    ret = CryptUnprotectDataNoUI(&in, NULL, NULL, NULL, NULL, 0,
                                 (const BYTE *)"xproc-pw", 8, &out);
    ok(ret, "child CryptUnprotectDataNoUI failed: %lu\n", GetLastError());
    if (ret)
    {
        ok(out.cbData == sizeof(cross_proc_plain) &&
           !memcmp(out.pbData, cross_proc_plain, sizeof(cross_proc_plain)),
           "child DPAPI blob payload mismatch\n");
        LocalFree(out.pbData);
    }
}

static void test_cross_process(const char *argv0)
{
    BYTE same_buf[32], cross_buf[32];
    char same_hex[65], cross_hex[65], blob_hex[2048];
    char cmdline[3072];
    DATA_BLOB in = { sizeof(cross_proc_plain), (BYTE *)cross_proc_plain }, out = { 0, NULL };
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    DWORD exit_code = 1;
    BOOL ret;

    memcpy(same_buf, cross_proc_plain, sizeof(same_buf));
    memcpy(cross_buf, cross_proc_plain, sizeof(cross_buf));

    ok(CryptProtectMemory(same_buf, sizeof(same_buf), CRYPTPROTECTMEMORY_SAME_PROCESS),
       "parent protect SAME_PROCESS failed\n");
    ok(CryptProtectMemory(cross_buf, sizeof(cross_buf), CRYPTPROTECTMEMORY_CROSS_PROCESS),
       "parent protect CROSS_PROCESS failed\n");
    ok(CryptProtectDataNoUI(&in, L"xproc", NULL, NULL, NULL, 0,
                            (const BYTE *)"xproc-pw", 8, &out),
       "parent CryptProtectDataNoUI failed\n");

    bytes_to_hex(same_buf, sizeof(same_buf), same_hex);
    bytes_to_hex(cross_buf, sizeof(cross_buf), cross_hex);
    bytes_to_hex(out.pbData, out.cbData, blob_hex);
    LocalFree(out.pbData);

    sprintf(cmdline, "\"%s\" dpapi child %s %s %s", argv0, same_hex, cross_hex, blob_hex);
    ret = CreateProcessA(NULL, cmdline, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    ok(ret, "CreateProcessA failed: %lu\n", GetLastError());
    if (ret)
    {
        ok(WaitForSingleObject(pi.hProcess, 30000) == WAIT_OBJECT_0, "child wait timed out\n");
        ok(GetExitCodeProcess(pi.hProcess, &exit_code), "GetExitCodeProcess failed\n");
        ok(exit_code == 0, "child exited with %lu\n", exit_code);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
}

static void run_wow64_write(const char *path)
{
    static const BYTE msg[] = "WoW64-CrossArch-DPAPI-Blob-Secret";
    static const BYTE pw[] = "WoW64Pass";
    DATA_BLOB in = { sizeof(msg), (BYTE *)msg }, out = { 0, NULL };
    BYTE mem_buf[32];
    HANDLE hf;
    DWORD written;

    memcpy(mem_buf, cross_proc_plain, sizeof(mem_buf));
    ok(CryptProtectMemory(mem_buf, sizeof(mem_buf), CRYPTPROTECTMEMORY_CROSS_PROCESS),
       "wow64_write CryptProtectMemory failed\n");
    ok(CryptProtectDataNoUI(&in, L"WoW64Blob", NULL, NULL, NULL, 0, pw, sizeof(pw), &out),
       "wow64_write CryptProtectDataNoUI failed\n");

    hf = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    ok(hf != INVALID_HANDLE_VALUE, "CreateFileA(%s) failed: %lu\n", path, GetLastError());
    if (hf != INVALID_HANDLE_VALUE)
    {
        WriteFile(hf, mem_buf, sizeof(mem_buf), &written, NULL);
        WriteFile(hf, &out.cbData, sizeof(DWORD), &written, NULL);
        WriteFile(hf, out.pbData, out.cbData, &written, NULL);
        CloseHandle(hf);
    }
    LocalFree(out.pbData);
}

static void run_wow64_read(const char *path)
{
    static const BYTE msg[] = "WoW64-CrossArch-DPAPI-Blob-Secret";
    static const BYTE pw[] = "WoW64Pass";
    BYTE mem_buf[32], blob_buf[2048];
    DWORD cb = 0, got = 0;
    DATA_BLOB in, out = { 0, NULL };
    LPWSTR descr = NULL;
    HANDLE hf;

    hf = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    ok(hf != INVALID_HANDLE_VALUE, "CreateFileA(%s) failed: %lu\n", path, GetLastError());
    if (hf == INVALID_HANDLE_VALUE) return;

    ok(ReadFile(hf, mem_buf, sizeof(mem_buf), &got, NULL) && got == sizeof(mem_buf), "read mem_buf\n");
    ok(ReadFile(hf, &cb, sizeof(DWORD), &got, NULL) && got == sizeof(DWORD) && cb <= sizeof(blob_buf), "read cb\n");
    ok(ReadFile(hf, blob_buf, cb, &got, NULL) && got == cb, "read blob\n");
    CloseHandle(hf);

    ok(CryptUnprotectMemory(mem_buf, sizeof(mem_buf), CRYPTPROTECTMEMORY_CROSS_PROCESS),
       "wow64_read CryptUnprotectMemory failed\n");
    ok(!memcmp(mem_buf, cross_proc_plain, sizeof(mem_buf)), "wow64 CROSS_PROCESS memory mismatch\n");

    in.cbData = cb;
    in.pbData = blob_buf;
    ok(CryptUnprotectDataNoUI(&in, &descr, NULL, NULL, NULL, 0, pw, sizeof(pw), &out),
       "wow64_read CryptUnprotectDataNoUI failed: %lu\n", GetLastError());
    if (out.pbData)
    {
        ok(out.cbData == sizeof(msg) && !memcmp(out.pbData, msg, sizeof(msg)), "wow64 blob payload mismatch\n");
        ok(descr && !wcscmp(descr, L"WoW64Blob"), "wow64 blob descr mismatch\n");
        LocalFree(out.pbData);
    }
    LocalFree(descr);
}

START_TEST(dpapi)
{
    char **argv;
    int argc = winetest_get_mainargs(&argv);

    if (argc >= 6 && !strcmp(argv[2], "child"))
    {
        run_child_check(argv[3], argv[4], argv[5]);
        return;
    }
    if (argc >= 4 && !strcmp(argv[2], "wow64_write"))
    {
        run_wow64_write(argv[3]);
        return;
    }
    if (argc >= 4 && !strcmp(argv[2], "wow64_read"))
    {
        run_wow64_read(argv[3]);
        return;
    }

    test_exports();
    test_protect_data_noui();
    test_protect_memory();
    test_update_protected_state();
    test_reset_machine_credentials();
    test_identify_protection();
    test_cross_process(argv[0]);
}
