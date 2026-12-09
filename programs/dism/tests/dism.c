/*
 * Conformance tests for dism.exe CLI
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
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "wine/test.h"

static BOOL run_dism(const WCHAR *args, DWORD *exit_code, char *out_buf, size_t out_cap)
{
    WCHAR sysdir[MAX_PATH], cmd[1024];
    SECURITY_ATTRIBUTES sa;
    HANDLE hread = NULL, hwrite = NULL;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    DWORD rd = 0, wait_res;
    size_t total = 0;

    if (out_buf && out_cap) out_buf[0] = 0;

    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle = TRUE;
    if (!CreatePipe(&hread, &hwrite, &sa, 0))
    {
        ok(0, "CreatePipe failed: %lu\n", GetLastError());
        return FALSE;
    }
    SetHandleInformation(hread, HANDLE_FLAG_INHERIT, 0);

    GetSystemDirectoryW(sysdir, ARRAY_SIZE(sysdir));
    swprintf(cmd, ARRAY_SIZE(cmd), L"\"%s\\dism.exe\" %s", sysdir, args);

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = hwrite;
    si.hStdError = hwrite;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    memset(&pi, 0, sizeof(pi));

    if (!CreateProcessW(NULL, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
    {
        ok(0, "CreateProcessW(%s) failed: %lu\n", wine_dbgstr_w(cmd), GetLastError());
        CloseHandle(hread);
        CloseHandle(hwrite);
        return FALSE;
    }
    CloseHandle(hwrite);

    while (ReadFile(hread, out_buf ? out_buf + total : NULL,
                    (out_buf && total + 1 < out_cap) ? (DWORD)(out_cap - 1 - total) : 0,
                    &rd, NULL) && rd > 0)
    {
        total += rd;
        if (out_buf && total + 1 >= out_cap)
        {
            char drain[256];
            while (ReadFile(hread, drain, sizeof(drain), &rd, NULL) && rd > 0) {}
            break;
        }
    }
    if (out_buf && out_cap) out_buf[total] = 0;
    CloseHandle(hread);

    wait_res = WaitForSingleObject(pi.hProcess, 30000);
    ok(wait_res == WAIT_OBJECT_0, "dism.exe timed out for %s\n", wine_dbgstr_w(args));
    if (wait_res != WAIT_OBJECT_0)
        TerminateProcess(pi.hProcess, 1);

    *exit_code = 0xdeadbeef;
    GetExitCodeProcess(pi.hProcess, exit_code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return wait_res == WAIT_OBJECT_0;
}

START_TEST(dism)
{
    static char output[32768];
    DWORD code = 0;

    /* 1. Help */
    if (run_dism(L"/?", &code, output, sizeof(output)))
    {
        ok(code == 0, "/? exit code %lu\n", code);
        ok(strstr(output, "/Online") != NULL, "help output missing /Online\n");
    }

    /* 2. Conflicting /Online and /Image -> 87 */
    if (run_dism(L"/Online /Image:C:\\foo /Get-Features", &code, output, sizeof(output)))
        ok(code == ERROR_INVALID_PARAMETER, "expected 87, got %lu\n", code);

    /* 3. Missing /Online or /Image on servicing command -> 87 */
    if (run_dism(L"/Get-Features", &code, output, sizeof(output)))
        ok(code == ERROR_INVALID_PARAMETER, "missing target expected 87, got %lu\n", code);

    /* 4. Unrecognized command -> 87 */
    if (run_dism(L"/Online /NoSuchCommand", &code, output, sizeof(output)))
        ok(code == ERROR_INVALID_PARAMETER, "unknown cmd expected 87, got %lu\n", code);

    /* 5. /Online /Get-Features lists NetFx3 and NetFx4-AdvSrvs */
    if (run_dism(L"/Online /Get-Features", &code, output, sizeof(output)))
    {
        ok(code == 0, "/Get-Features exit code %lu\n", code);
        ok(strstr(output, "NetFx3") != NULL, "/Get-Features output missing NetFx3\n");
        ok(strstr(output, "NetFx4-AdvSrvs") != NULL, "/Get-Features output missing NetFx4-AdvSrvs\n");
    }

    /* 6. /Online /Get-Packages */
    if (run_dism(L"/Online /Get-Packages", &code, output, sizeof(output)))
    {
        ok(code == 0, "/Get-Packages exit code %lu\n", code);
        ok(strstr(output, "Foundation") != NULL, "/Get-Packages output missing Foundation\n");
    }

    /* 7. /Online /Enable-Feature /FeatureName:NetFx3 /All /NoRestart /Quiet */
    if (run_dism(L"/Online /Enable-Feature /FeatureName:NetFx3 /All /NoRestart /Quiet", &code, output, sizeof(output)))
        ok(code == 0 || code == ERROR_SUCCESS_REBOOT_REQUIRED, "Enable-Feature exit code %lu\n", code);

    /* 8. /Online /Get-FeatureInfo /FeatureName:NetFx3 shows State : Enabled */
    if (run_dism(L"/Online /Get-FeatureInfo /FeatureName:NetFx3", &code, output, sizeof(output)))
    {
        ok(code == 0, "/Get-FeatureInfo exit code %lu\n", code);
        ok(strstr(output, "State : Enabled") != NULL,
           "expected 'State : Enabled', got:\n%s\n", output);
    }

    /* 9. /Online /Disable-Feature /FeatureName:NetFx3 /NoRestart /Quiet */
    if (run_dism(L"/Online /Disable-Feature /FeatureName:NetFx3 /NoRestart /Quiet", &code, output, sizeof(output)))
        ok(code == 0 || code == ERROR_SUCCESS_REBOOT_REQUIRED, "Disable-Feature exit code %lu\n", code);

    if (run_dism(L"/Online /Get-FeatureInfo /FeatureName:NetFx3", &code, output, sizeof(output)))
    {
        ok(code == 0, "/Get-FeatureInfo after disable exit code %lu\n", code);
        ok(strstr(output, "State : Disabled") != NULL,
           "expected 'State : Disabled', got:\n%s\n", output);
    }

    /* 10. Unknown feature -> 0x800F080C */
    if (run_dism(L"/Online /Enable-Feature /FeatureName:NonExistentFeature_XYZ /Quiet", &code, output, sizeof(output)))
        ok(code == 0x800F080Cu, "unknown feature expected 0x800F080C, got %#lx\n", code);

    /* 11. Multiple commands must fail with 87 */
    if (run_dism(L"/Online /Get-Packages /Disable-Feature /FeatureName:NetFx3 /Quiet", &code, output, sizeof(output)))
        ok(code == ERROR_INVALID_PARAMETER, "multi-command expected 87, got %lu\n", code);

    /* 12. Malformed /LogLevel values must fail with 87 */
    if (run_dism(L"/Online /Get-Features /LogLevel:1abc /Quiet", &code, output, sizeof(output)))
        ok(code == ERROR_INVALID_PARAMETER, "/LogLevel:1abc expected 87, got %lu\n", code);

    if (run_dism(L"/Online /Get-Features /LogLevel:-4294967295 /Quiet", &code, output, sizeof(output)))
        ok(code == ERROR_INVALID_PARAMETER, "negative /LogLevel expected 87, got %lu\n", code);

    /* 13. Inline /Enable-Feature:<name> combined with /PackagePath: must not falsely fail CLI parse with 87 */
    if (run_dism(L"/Online /Enable-Feature:NetFx3 /PackagePath:C:\\nonexistent_wine_dism_pkg.cab /Quiet", &code, output, sizeof(output)))
        ok(code != ERROR_INVALID_PARAMETER && code != 0,
           "/Enable-Feature:... /PackagePath:... should pass CLI parse and fail open, got %#lx\n", code);
}
