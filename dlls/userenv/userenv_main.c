/*
 * Implementation of userenv.dll
 *
 * Copyright 2006 Mike McCormack for CodeWeavers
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

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winternl.h"
#include "winnls.h"
#include "sddl.h"
#include "objbase.h"
#include "userenv.h"
#include "lmcons.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL( userenv );

static BOOL get_reg_value(WCHAR *env, HKEY hkey, const WCHAR *name, WCHAR *val, DWORD size)
{
    DWORD type, res_size=0;

    if (RegQueryValueExW(hkey, name, 0, &type, NULL, &res_size) != ERROR_SUCCESS)
        return FALSE;

    if (type == REG_SZ)
    {
        if (res_size > size)
            return FALSE;

        return RegQueryValueExW(hkey, name, 0, NULL, (BYTE*)val, &size) == ERROR_SUCCESS;
    }
    else if (type == REG_EXPAND_SZ)
    {
        UNICODE_STRING us_buf, us_expanded;
        WCHAR *buf = HeapAlloc(GetProcessHeap(), 0, res_size);
        if (!buf)
            return FALSE;

        if (RegQueryValueExW(hkey, name, 0, NULL, (BYTE*)buf, &res_size) != ERROR_SUCCESS)
        {
            HeapFree(GetProcessHeap(), 0, buf);
            return FALSE;
        }

        RtlInitUnicodeString(&us_buf, buf);
        us_expanded.Buffer = val;
        us_expanded.MaximumLength = size;
        if (RtlExpandEnvironmentStrings_U(env, &us_buf, &us_expanded, &size) != STATUS_SUCCESS)
        {
            HeapFree(GetProcessHeap(), 0, buf);
            return FALSE;
        }

        HeapFree(GetProcessHeap(), 0, buf);
        return TRUE;
    }

    return FALSE;
}

static void set_env_var( WCHAR **env, const WCHAR *name, const WCHAR *val )
{
    UNICODE_STRING nameW, valW;

    RtlInitUnicodeString( &nameW, name );
    RtlInitUnicodeString( &valW, val );
    RtlSetEnvironmentVariable( env, &nameW, &valW );
}

static void set_registry_variables(WCHAR **env, HKEY hkey, DWORD type, BOOL set_path)
{
    UNICODE_STRING us_name, us_value;
    WCHAR name[1024], value[1024];
    DWORD ret, index, size;

    for (index = 0; ; index++)
    {
        size = ARRAY_SIZE(name);
        ret = RegEnumValueW(hkey, index, name, &size, NULL, NULL, NULL, NULL);
        if (ret != ERROR_SUCCESS)
            break;

        if (!wcsicmp(name, L"SystemRoot")) continue;
        if (!wcsicmp(name, L"SystemDrive")) continue;

        RtlInitUnicodeString(&us_name, name);
        us_value.Buffer = value;
        us_value.MaximumLength = sizeof(value);
        if (!wcsicmp(name, L"PATH") &&
                !RtlQueryEnvironmentVariable_U(*env, &us_name, &us_value))
        {
            if (!set_path)
                continue;

            size = lstrlenW(value)+1;
            if (!get_reg_value(*env, hkey, name, value+size,
                        sizeof(value)-size*sizeof(WCHAR)))
                continue;

            value[size] = ';';
            set_env_var(env, name, value);
            continue;
        }

        if (get_reg_value(*env, hkey, name, value, sizeof(value)) && value[0])
            set_env_var(env, name, value);
    }
}

static void set_wow64_environment(WCHAR **env)
{
    WCHAR buf[64];
    HKEY hkey;
    BOOL is_win64 = (sizeof(void *) > sizeof(int));
    BOOL is_wow64;

    IsWow64Process( GetCurrentProcess(), &is_wow64 );

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion",
            0, KEY_READ|KEY_WOW64_64KEY, &hkey))
        return;

    /* set the ProgramFiles variables */

    if (get_reg_value(*env, hkey, L"ProgramFilesDir", buf, sizeof(buf)))
    {
        if (is_win64 || is_wow64) set_env_var(env, L"ProgramW6432", buf);
        if (is_win64 || !is_wow64) set_env_var(env, L"ProgramFiles", buf);
    }
    if (get_reg_value(*env, hkey, L"ProgramFilesDir (x86)", buf, sizeof(buf)))
    {
        if (is_win64 || is_wow64) set_env_var(env, L"ProgramFiles(x86)", buf);
        if (is_wow64) set_env_var(env, L"ProgramFiles", buf);
    }

    /* set the CommonProgramFiles variables */

    if (get_reg_value(*env, hkey, L"CommonFilesDir", buf, sizeof(buf)))
    {
        if (is_win64 || is_wow64) set_env_var(env, L"CommonProgramW6432", buf);
        if (is_win64 || !is_wow64) set_env_var(env, L"CommonProgramFiles", buf);
    }
    if (get_reg_value(*env, hkey, L"CommonFilesDir (x86)", buf, sizeof(buf)))
    {
        if (is_win64 || is_wow64) set_env_var(env, L"CommonProgramFiles(x86)", buf);
        if (is_wow64) set_env_var(env, L"CommonProgramFiles", buf);
    }

    RegCloseKey(hkey);
}

BOOL WINAPI CreateEnvironmentBlock( LPVOID* lpEnvironment,
                     HANDLE hToken, BOOL bInherit )
{
    static const WCHAR env_keyW[] = L"System\\CurrentControlSet\\Control\\Session Manager\\Environment";
    static const WCHAR profile_keyW[] = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\ProfileList";

    WCHAR *env, buf[UNICODE_STRING_MAX_CHARS], profiles_dir[MAX_PATH], username[UNLEN + 1];
    DWORD len;
    HKEY hkey, hsubkey;

    TRACE("%p %p %d\n", lpEnvironment, hToken, bInherit );

    if (!lpEnvironment)
        return FALSE;

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, env_keyW, 0, KEY_READ, &hkey) != ERROR_SUCCESS)
        return FALSE;

    if (RtlCreateEnvironment(bInherit, &env) != STATUS_SUCCESS)
    {
        RegCloseKey(hkey);
        return FALSE;
    }

    if (!GetEnvironmentVariableW(L"SystemRoot", buf, UNICODE_STRING_MAX_CHARS))
    {
        if (!get_reg_value(env, hkey, L"SystemRoot", buf, UNICODE_STRING_MAX_CHARS))
        {
            buf[0] = 0;
            WARN("SystemRoot variable not set\n");
        }
    }
    set_env_var(&env, L"SystemRoot", buf);

    if (!GetEnvironmentVariableW(L"SystemDrive", buf, UNICODE_STRING_MAX_CHARS))
    {
        if (!get_reg_value(env, hkey, L"SystemDrive", buf, UNICODE_STRING_MAX_CHARS))
        {
            buf[0] = 0;
            WARN("SystemDrive variable not set\n");
        }
    }
    set_env_var(&env, L"SystemDrive", buf);

    set_registry_variables(&env, hkey, REG_SZ, !bInherit);
    set_registry_variables(&env, hkey, REG_EXPAND_SZ, !bInherit);

    if (RegOpenKeyExW(hkey, L"Environment", 0, KEY_READ, &hsubkey) == ERROR_SUCCESS)
    {
        set_registry_variables(&env, hsubkey, REG_SZ, !bInherit);
        set_registry_variables(&env, hsubkey, REG_EXPAND_SZ, !bInherit);
        RegCloseKey(hsubkey);
    }

    if (RegOpenKeyExW(hkey, L"Volatile Environment", 0, KEY_READ, &hsubkey) == ERROR_SUCCESS)
    {
        set_registry_variables(&env, hsubkey, REG_SZ, !bInherit);
        set_registry_variables(&env, hsubkey, REG_EXPAND_SZ, !bInherit);
        RegCloseKey(hsubkey);
    }
    RegCloseKey(hkey);

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, profile_keyW, 0, KEY_READ, &hkey) == ERROR_SUCCESS)
    {
        if (get_reg_value(env, hkey, L"ProfilesDirectory", profiles_dir, MAX_PATH - sizeof(WCHAR)))
        {
            len = lstrlenW(profiles_dir);
            if (profiles_dir[len-1] != '\\')
            {
                profiles_dir[len++] = '\\';
                profiles_dir[len] = '\0';
            }

            if (get_reg_value(env, hkey, L"ProgramData", buf, UNICODE_STRING_MAX_CHARS))
            {
                set_env_var(&env, L"ALLUSERSPROFILE", buf);
                set_env_var(&env, L"ProgramData", buf);
            }
        }
        else
        {
            profiles_dir[0] = 0;
        }

        RegCloseKey(hkey);
    }

    len = ARRAY_SIZE(buf);
    if (GetComputerNameW(buf, &len))
        set_env_var(&env, L"COMPUTERNAME", buf);

    set_wow64_environment(&env);

    if (!hToken)
    {
        if (profiles_dir[0])
        {
            len = lstrlenW(profiles_dir);
            if (len * sizeof(WCHAR) + sizeof(L"Default") < sizeof(buf))
            {
                wcscpy(buf, profiles_dir);
                wcscat(buf, L"Default");
                set_env_var(&env, L"USERPROFILE", buf);
            }
        }

        wcscpy(buf, L".Default");
    }
    else
    {
        TOKEN_USER *token_user = NULL;
        SID_NAME_USE use;
        WCHAR *sidW, domain[MAX_PATH];
        DWORD size, domain_size = ARRAY_SIZE(domain);

        if (GetTokenInformation(hToken, TokenUser, NULL, 0, &len) ||
                GetLastError()!=ERROR_INSUFFICIENT_BUFFER ||
                !(token_user = HeapAlloc(GetProcessHeap(), 0, len)) ||
                !GetTokenInformation(hToken, TokenUser, token_user, len, &len) ||
                !ConvertSidToStringSidW(token_user->User.Sid, &sidW))
        {
            HeapFree(GetProcessHeap(), 0, token_user);
            RtlDestroyEnvironment(env);
            return FALSE;
        }

        size = ARRAY_SIZE(username);
        if (LookupAccountSidW(NULL, token_user->User.Sid, username, &size, domain, &domain_size, &use))
        {
            BOOL is_local_system, is_local_service, is_network_service;

            set_env_var(&env, L"USERNAME", username);

            is_local_system = IsWellKnownSid(token_user->User.Sid, WinLocalSystemSid);
            is_local_service = IsWellKnownSid(token_user->User.Sid, WinLocalServiceSid);
            is_network_service = IsWellKnownSid(token_user->User.Sid, WinNetworkServiceSid);
            if (is_local_system || is_local_service || is_network_service)
            {
                GetWindowsDirectoryW(profiles_dir, ARRAY_SIZE(profiles_dir));
                if (is_local_system)
                    wcscat(profiles_dir, L"\\system32\\config\\systemprofile");
                else if (is_local_service)
                    wcscat(profiles_dir, L"\\ServiceProfiles\\LocalService");
                else
                    wcscat(profiles_dir, L"\\ServiceProfiles\\NetworkService");
                set_env_var(&env, L"USERPROFILE", profiles_dir);

                wcscpy(buf, profiles_dir);
                wcscat(buf, L"\\AppData\\Roaming");
                set_env_var(&env, L"APPDATA", buf);

                wcscpy(buf, profiles_dir);
                wcscat(buf, L"\\AppData\\Local");
                set_env_var(&env, L"LOCALAPPDATA", buf);
            }
            else if (profiles_dir[0])
            {
                wcscpy(buf, profiles_dir);
                wcscat(buf, username);
                set_env_var(&env, L"USERPROFILE", buf);
            }
        }

        HeapFree(GetProcessHeap(), 0, token_user);
        lstrcpyW(buf, sidW);
        LocalFree(sidW);
    }

    if (RegOpenKeyExW(HKEY_USERS, buf, 0, KEY_READ, &hkey) == ERROR_SUCCESS)
    {
        if (RegOpenKeyExW(hkey, L"Environment", 0, KEY_READ, &hsubkey) == ERROR_SUCCESS)
        {
            set_registry_variables(&env, hsubkey, REG_SZ, !bInherit);
            set_registry_variables(&env, hsubkey, REG_EXPAND_SZ, !bInherit);
            RegCloseKey(hsubkey);
        }

        if (RegOpenKeyExW(hkey, L"Volatile Environment", 0, KEY_READ, &hsubkey) == ERROR_SUCCESS)
        {
            set_registry_variables(&env, hsubkey, REG_SZ, !bInherit);
            set_registry_variables(&env, hsubkey, REG_EXPAND_SZ, !bInherit);
            RegCloseKey(hsubkey);
        }
        RegCloseKey(hkey);
    }

    *lpEnvironment = env;
    return TRUE;
}

BOOL WINAPI DestroyEnvironmentBlock(LPVOID lpEnvironment)
{
    NTSTATUS r;

    TRACE("%p\n", lpEnvironment);
    r = RtlDestroyEnvironment(lpEnvironment);
    if (r == STATUS_SUCCESS)
        return TRUE;
    return FALSE;
}

BOOL WINAPI ExpandEnvironmentStringsForUserA( HANDLE hToken, LPCSTR lpSrc,
                     LPSTR lpDest, DWORD dwSize )
{
    BOOL ret;

    TRACE("%p %s %p %ld\n", hToken, debugstr_a(lpSrc), lpDest, dwSize);

    ret = ExpandEnvironmentStringsA( lpSrc, lpDest, dwSize );
    TRACE("<- %s\n", debugstr_a(lpDest));
    return ret;
}

BOOL WINAPI ExpandEnvironmentStringsForUserW( HANDLE hToken, LPCWSTR lpSrc,
                     LPWSTR lpDest, DWORD dwSize )
{
    BOOL ret;

    TRACE("%p %s %p %ld\n", hToken, debugstr_w(lpSrc), lpDest, dwSize);

    ret = ExpandEnvironmentStringsW( lpSrc, lpDest, dwSize );
    TRACE("<- %s\n", debugstr_w(lpDest));
    return ret;
}

BOOL WINAPI GetDefaultUserProfileDirectoryA( LPSTR lpProfileDir, LPDWORD lpcchSize )
{
    FIXME("%p %p\n", lpProfileDir, lpcchSize );
    return FALSE;
}

BOOL WINAPI GetDefaultUserProfileDirectoryW( LPWSTR lpProfileDir, LPDWORD lpcchSize )
{
    FIXME("%p %p\n", lpProfileDir, lpcchSize );
    return FALSE;
}

BOOL WINAPI GetUserProfileDirectoryA( HANDLE hToken, LPSTR lpProfileDir,
                     LPDWORD lpcchSize )
{
    BOOL ret;
    WCHAR *dirW = NULL;

    TRACE( "%p %p %p\n", hToken, lpProfileDir, lpcchSize );

    if (!lpProfileDir || !lpcchSize)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    if (!(dirW = HeapAlloc( GetProcessHeap(), 0, *lpcchSize * sizeof(WCHAR) )))
        return FALSE;

    if ((ret = GetUserProfileDirectoryW( hToken, dirW, lpcchSize )))
        WideCharToMultiByte( CP_ACP, 0, dirW, *lpcchSize, lpProfileDir, *lpcchSize, NULL, NULL );

    HeapFree( GetProcessHeap(), 0, dirW );
    return ret;
}

BOOL WINAPI GetUserProfileDirectoryW( HANDLE hToken, LPWSTR lpProfileDir,
                     LPDWORD lpcchSize )
{
    TOKEN_USER *t;
    WCHAR *userW = NULL, *dirW = NULL, *domainW = NULL;
    DWORD len, dir_len, domain_len;
    SID_NAME_USE use;
    BOOL ret = FALSE;

    TRACE( "%p %p %p\n", hToken, lpProfileDir, lpcchSize );

    if (!lpcchSize)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    len = 0;
    GetTokenInformation( hToken, TokenUser, NULL, 0, &len );
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) return FALSE;
    if (!(t = HeapAlloc( GetProcessHeap(), 0, len ))) return FALSE;
    if (!GetTokenInformation( hToken, TokenUser, t, len, &len )) goto done;

    len = domain_len = 0;
    LookupAccountSidW( NULL, t->User.Sid, NULL, &len, NULL, &domain_len, NULL );
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) goto done;
    if (!(userW = HeapAlloc( GetProcessHeap(), 0, len * sizeof(WCHAR) ))) goto done;
    if (!(domainW = HeapAlloc( GetProcessHeap(), 0, domain_len * sizeof(WCHAR) ))) goto done;
    if (!LookupAccountSidW( NULL, t->User.Sid, userW, &len, domainW, &domain_len, &use )) goto done;

    dir_len = 0;
    GetProfilesDirectoryW( NULL, &dir_len );
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) goto done;
    if (!(dirW = HeapAlloc( GetProcessHeap(), 0, (dir_len + 1) * sizeof(WCHAR) ))) goto done;
    if (!GetProfilesDirectoryW( dirW, &dir_len )) goto done;

    len += dir_len + 2;
    if (*lpcchSize < len || !lpProfileDir)
    {
        SetLastError( ERROR_INSUFFICIENT_BUFFER );
        *lpcchSize = len;
        goto done;
    }
    lstrcpyW( lpProfileDir, dirW );
    lstrcatW( lpProfileDir, L"\\" );
    lstrcatW( lpProfileDir, userW );
    *lpcchSize = len;
    ret = TRUE;

done:
    HeapFree( GetProcessHeap(), 0, t );
    HeapFree( GetProcessHeap(), 0, domainW );
    HeapFree( GetProcessHeap(), 0, userW );
    HeapFree( GetProcessHeap(), 0, dirW );
    return ret;
}

static const char ProfileListA[] = "Software\\Microsoft\\Windows NT\\CurrentVersion\\ProfileList";

BOOL WINAPI GetProfilesDirectoryA( LPSTR lpProfilesDir, LPDWORD lpcchSize )
{
    static const char ProfilesDirectory[] = "ProfilesDirectory";
    LONG l;
    HKEY key;
    BOOL ret = FALSE;
    DWORD len = 0, expanded_len;
    LPSTR unexpanded_profiles_dir = NULL;

    TRACE("%p %p\n", lpProfilesDir, lpcchSize );

    if (!lpProfilesDir || !lpcchSize)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    l = RegOpenKeyExA(HKEY_LOCAL_MACHINE, ProfileListA, 0, KEY_READ, &key);
    if (l)
    {
        SetLastError(l);
        return FALSE;
    }
    l = RegQueryValueExA(key, ProfilesDirectory, NULL, NULL, NULL, &len);
    if (l)
    {
        SetLastError(l);
        goto end;
    }
    unexpanded_profiles_dir = HeapAlloc(GetProcessHeap(), 0, len);
    if (!unexpanded_profiles_dir)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        goto end;
    }
    l = RegQueryValueExA(key, ProfilesDirectory, NULL, NULL,
                             (BYTE *)unexpanded_profiles_dir, &len);
    if (l)
    {
        SetLastError(l);
        goto end;
    }
    expanded_len = ExpandEnvironmentStringsA(unexpanded_profiles_dir, NULL, 0);
    /* The returned length doesn't include the NULL terminator. */
    if (*lpcchSize < expanded_len - 1)
    {
        *lpcchSize = expanded_len - 1;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        goto end;
    }
    *lpcchSize = expanded_len - 1;
    /* The return value is also the expected length. */
    ret = ExpandEnvironmentStringsA(unexpanded_profiles_dir, lpProfilesDir, expanded_len);
end:
    HeapFree(GetProcessHeap(), 0, unexpanded_profiles_dir);
    RegCloseKey(key);
    return ret;
}

BOOL WINAPI GetProfilesDirectoryW( LPWSTR lpProfilesDir, LPDWORD lpcchSize )
{
    LONG l;
    HKEY key;
    BOOL ret = FALSE;
    DWORD len = 0, expanded_len;
    LPWSTR unexpanded_profiles_dir = NULL;

    TRACE("%p %p\n", lpProfilesDir, lpcchSize );

    if (!lpcchSize)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    l = RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                      L"Software\\Microsoft\\Windows NT\\CurrentVersion\\ProfileList",
                      0, KEY_READ, &key);
    if (l)
    {
        SetLastError(l);
        return FALSE;
    }
    l = RegQueryValueExW(key, L"ProfilesDirectory", NULL, NULL, NULL, &len);
    if (l)
    {
        SetLastError(l);
        goto end;
    }
    unexpanded_profiles_dir = HeapAlloc(GetProcessHeap(), 0, len);
    if (!unexpanded_profiles_dir)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        goto end;
    }
    l = RegQueryValueExW(key, L"ProfilesDirectory", NULL, NULL,
                             (BYTE *)unexpanded_profiles_dir, &len);
    if (l)
    {
        SetLastError(l);
        goto end;
    }
    expanded_len = ExpandEnvironmentStringsW(unexpanded_profiles_dir, NULL, 0);
    /* The returned length doesn't include the NULL terminator. */
    if (*lpcchSize < expanded_len - 1 || !lpProfilesDir)
    {
        *lpcchSize = expanded_len - 1;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        goto end;
    }
    *lpcchSize = expanded_len - 1;
    /* The return value is also the expected length. */
    ret = ExpandEnvironmentStringsW(unexpanded_profiles_dir, lpProfilesDir,
                                    expanded_len) - 1;
end:
    HeapFree(GetProcessHeap(), 0, unexpanded_profiles_dir);
    RegCloseKey(key);
    return ret;
}

BOOL WINAPI GetAllUsersProfileDirectoryA( LPSTR lpProfileDir, LPDWORD lpcchSize )
{
    FIXME("%p %p\n", lpProfileDir, lpcchSize);
    return FALSE;
}

BOOL WINAPI GetAllUsersProfileDirectoryW( LPWSTR lpProfileDir, LPDWORD lpcchSize )
{
    FIXME("%p %p\n", lpProfileDir, lpcchSize);
    return FALSE;
}

BOOL WINAPI GetProfileType( DWORD *pdwFlags )
{
    FIXME("%p\n", pdwFlags );
    *pdwFlags = 0;
    return TRUE;
}

BOOL WINAPI LoadUserProfileA( HANDLE hToken, LPPROFILEINFOA lpProfileInfo )
{
    FIXME("%p %p\n", hToken, lpProfileInfo );
    lpProfileInfo->hProfile = HKEY_CURRENT_USER;
    return TRUE;
}

BOOL WINAPI LoadUserProfileW( HANDLE hToken, LPPROFILEINFOW lpProfileInfo )
{
    FIXME("%p %p\n", hToken, lpProfileInfo );
    lpProfileInfo->hProfile = HKEY_CURRENT_USER;
    return TRUE;
}

BOOL WINAPI RegisterGPNotification( HANDLE event, BOOL machine )
{
    FIXME("%p %d\n", event, machine );
    return TRUE;
}

BOOL WINAPI UnregisterGPNotification( HANDLE event )
{
    FIXME("%p\n", event );
    return TRUE;
}

BOOL WINAPI UnloadUserProfile( HANDLE hToken, HANDLE hProfile )
{
    FIXME("(%p, %p): stub\n", hToken, hProfile);
    return FALSE;
}

HANDLE WINAPI EnterCriticalPolicySection(BOOL bMachine)
{
    FIXME("(%x)\n", bMachine);
    SetLastError(ERROR_ACCESS_DENIED);
    return NULL;
}

BOOL WINAPI LeaveCriticalPolicySection(HANDLE hSection)
{
    FIXME("(%p)\n", hSection);
    return TRUE;
}

DWORD WINAPI GetAppliedGPOListW(DWORD dwFlags, LPCWSTR pMachineName, PSID pSidUser, GUID *pGuidExtension,
        PGROUP_POLICY_OBJECTW *ppGPOList)
{
    FIXME("(%lx %s %p %s %p)\n", dwFlags, debugstr_w(pMachineName), pSidUser, debugstr_guid(pGuidExtension), ppGPOList);
    return ERROR_ACCESS_DENIED;
}

/******************************************************************************
 *              USERENV.138
 *
 * Create .lnk file
 *
 * PARAMETERS
 *   int     csidl               [in] well-known directory location to create link in
 *   LPCSTR lnk_dir              [in] directory (relative to directory specified by csidl) to create link in
 *   LPCSTR lnk_filename         [in] filename of the link file without .lnk extension
 *   LPCSTR lnk_target           [in] file/directory pointed to by link
 *   LPCSTR lnk_iconfile         [in] link icon resource filename
 *   DWORD   lnk_iconid          [in] link icon resource id in file referred by lnk_iconfile
 *   LPCSTR work_directory       [in] link target's work directory
 *   WORD    hotkey              [in] link hotkey (virtual key id)
 *   DWORD   win_state           [in] initial window size (SW_SHOWMAXIMIZED to start maximized,
 *                                     SW_SHOWMINNOACTIVE to start minimized, everything else is default state)
 *   LPCSTR comment              [in] comment - link's comment
 *   LPCSTR loc_filename_resfile [in] resource file which holds localized filename for this link file
 *   DWORD   loc_filename_resid  [in] resource id for this link file's localized filename
 *
 * RETURNS
 *    TRUE:  Link file was successfully created
 *    FALSE: Link file was not created
 */
BOOL WINAPI USERENV_138( int csidl, LPCSTR lnk_dir, LPCSTR lnk_filename,
            LPCSTR lnk_target, LPCSTR lnk_iconfile, DWORD lnk_iconid,
            LPCSTR work_directory, WORD hotkey, DWORD win_state, LPCSTR comment,
            LPCSTR loc_filename_resfile, DWORD loc_filename_resid)
{
    FIXME("(%d,%s,%s,%s,%s,%ld,%s,0x%x,%ld,%s,%s,%ld) - stub\n", csidl, debugstr_a(lnk_dir),
            debugstr_a(lnk_filename), debugstr_a(lnk_target), debugstr_a(lnk_iconfile),
            lnk_iconid, debugstr_a(work_directory), hotkey, win_state,
            debugstr_a(comment), debugstr_a(loc_filename_resfile), loc_filename_resid );

    return FALSE;
}

static void hash_appcontainer_name(const WCHAR *name, DWORD out[7])
{
    static const DWORD init[7] =
    {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab
    };
    DWORD h[7];
    unsigned i, pos = 0;

    memcpy(h, init, sizeof(h));
    while (name[pos])
    {
        WCHAR ch = towlower(name[pos]);
        unsigned idx = pos % 7;
        h[idx] = (h[idx] ^ ch) * 0x01000193u;
        h[(idx + 1) % 7] += (h[idx] >> 13) | (h[idx] << 19);
        pos++;
    }
    for (i = 0; i < 7; i++)
    {
        h[i] ^= h[(i + 3) % 7] >> 7;
        out[i] = h[i];
    }
}

HRESULT WINAPI DeriveAppContainerSidFromAppContainerName(PCWSTR container_name, PSID *container_sid)
{
    static SID_IDENTIFIER_AUTHORITY app_pkg_auth = { { 0, 0, 0, 0, 0, 15 } };
    DWORD sub[7];

    TRACE("(%s, %p)\n", debugstr_w(container_name), container_sid);

    if (!container_sid)
        return E_INVALIDARG;
    *container_sid = NULL;

    if (!container_name || !*container_name)
        return E_INVALIDARG;

    hash_appcontainer_name(container_name, sub);
    if (!AllocateAndInitializeSid(&app_pkg_auth, 8, 2,
                                  sub[0], sub[1], sub[2], sub[3], sub[4], sub[5], sub[6],
                                  container_sid))
        return HRESULT_FROM_WIN32(GetLastError());

    return S_OK;
}

HRESULT WINAPI DeriveRestrictedAppContainerSidFromAppContainerSidAndRestrictedName(
    PSID app_container_sid, PCWSTR restricted_name, PSID *restricted_sid)
{
    WCHAR *sid_str = NULL, *combined;
    SIZE_T len;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", app_container_sid, debugstr_w(restricted_name), restricted_sid);

    if (!restricted_sid)
        return E_INVALIDARG;
    *restricted_sid = NULL;

    if (!app_container_sid || !IsValidSid(app_container_sid) || !restricted_name || !*restricted_name)
        return E_INVALIDARG;

    if (!ConvertSidToStringSidW(app_container_sid, &sid_str))
        return HRESULT_FROM_WIN32(GetLastError());

    len = lstrlenW(sid_str) + lstrlenW(restricted_name) + 2;
    combined = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
    if (!combined)
    {
        LocalFree(sid_str);
        return E_OUTOFMEMORY;
    }

    lstrcpyW(combined, sid_str);
    lstrcatW(combined, L"/");
    lstrcatW(combined, restricted_name);
    LocalFree(sid_str);

    hr = DeriveAppContainerSidFromAppContainerName(combined, restricted_sid);
    HeapFree(GetProcessHeap(), 0, combined);
    return hr;
}

HRESULT WINAPI CreateAppContainerProfile(PCWSTR container_name, PCWSTR display_name, PCWSTR description,
                                         PSID_AND_ATTRIBUTES capabilities, DWORD capability_count,
                                         PSID *container_sid)
{
    WCHAR key_path[512], *sid_str = NULL;
    DWORD disp = 0;
    HKEY hkey = NULL;
    PSID sid = NULL;
    HRESULT hr;
    LSTATUS st;

    TRACE("(%s, %s, %s, %p, %lu, %p)\n", debugstr_w(container_name), debugstr_w(display_name),
          debugstr_w(description), capabilities, capability_count, container_sid);

    if (!container_sid)
        return E_INVALIDARG;
    *container_sid = NULL;

    if (!container_name || !*container_name || !display_name || !*display_name)
        return E_INVALIDARG;
    if (capability_count && !capabilities)
        return E_INVALIDARG;

    hr = DeriveAppContainerSidFromAppContainerName(container_name, &sid);
    if (FAILED(hr))
        return hr;

    if (ConvertSidToStringSidW(sid, &sid_str))
    {
        lstrcpyW(key_path, L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\CurrentVersion\\AppContainer\\Mappings\\");
        lstrcatW(key_path, sid_str);
        st = RegCreateKeyExW(HKEY_CURRENT_USER, key_path, 0, NULL, 0, KEY_WRITE, NULL, &hkey, &disp);
        if (st == ERROR_SUCCESS)
        {
            RegSetValueExW(hkey, L"Moniker", 0, REG_SZ, (const BYTE *)container_name,
                           (lstrlenW(container_name) + 1) * sizeof(WCHAR));
            RegSetValueExW(hkey, L"DisplayName", 0, REG_SZ, (const BYTE *)display_name,
                           (lstrlenW(display_name) + 1) * sizeof(WCHAR));
            RegCloseKey(hkey);
        }
        LocalFree(sid_str);
        if (st == ERROR_SUCCESS && disp == REG_OPENED_EXISTING_KEY)
        {
            FreeSid(sid);
            return HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);
        }
    }

    *container_sid = sid;
    return S_OK;
}

HRESULT WINAPI DeleteAppContainerProfile(PCWSTR container_name)
{
    WCHAR key_path[512], *sid_str = NULL;
    PSID sid = NULL;
    HRESULT hr;

    TRACE("(%s)\n", debugstr_w(container_name));

    if (!container_name || !*container_name)
        return E_INVALIDARG;

    hr = DeriveAppContainerSidFromAppContainerName(container_name, &sid);
    if (FAILED(hr))
        return hr;

    if (ConvertSidToStringSidW(sid, &sid_str))
    {
        lstrcpyW(key_path, L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\CurrentVersion\\AppContainer\\Mappings\\");
        lstrcatW(key_path, sid_str);
        RegDeleteTreeW(HKEY_CURRENT_USER, key_path);
        LocalFree(sid_str);
    }

    FreeSid(sid);
    return S_OK;
}

HRESULT WINAPI GetAppContainerFolderPath(PCWSTR container_sid, PWSTR *folder_path)
{
    WCHAR local_app[MAX_PATH], full[MAX_PATH * 2];
    DWORD len;
    PWSTR out;

    TRACE("(%s, %p)\n", debugstr_w(container_sid), folder_path);

    if (!folder_path)
        return E_INVALIDARG;
    *folder_path = NULL;

    if (!container_sid || !*container_sid)
        return E_INVALIDARG;

    len = GetEnvironmentVariableW(L"LOCALAPPDATA", local_app, ARRAY_SIZE(local_app));
    if (!len || len >= ARRAY_SIZE(local_app))
        lstrcpyW(local_app, L"C:\\users\\Public\\AppData\\Local");

    lstrcpyW(full, local_app);
    lstrcatW(full, L"\\Packages\\");
    lstrcatW(full, container_sid);
    lstrcatW(full, L"\\AC");

    len = (lstrlenW(full) + 1) * sizeof(WCHAR);
    out = HeapAlloc(GetProcessHeap(), 0, len);
    if (!out)
        return E_OUTOFMEMORY;

    memcpy(out, full, len);
    *folder_path = out;
    return S_OK;
}

HRESULT WINAPI GetAppContainerRegistryLocation(REGSAM desired_access, PHKEY phkey)
{
    LSTATUS st;

    TRACE("(%#lx, %p)\n", desired_access, phkey);

    if (!phkey)
        return E_INVALIDARG;
    *phkey = NULL;

    st = RegCreateKeyExW(HKEY_CURRENT_USER,
                         L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\CurrentVersion\\AppContainer\\Storage",
                         0, NULL, 0, desired_access, NULL, phkey, NULL);
    return HRESULT_FROM_WIN32(st);
}

HRESULT WINAPI CreateProfile(LPCWSTR user_sid, LPCWSTR user_name, LPWSTR profile_path, DWORD cch_path)
{
    DWORD size;

    TRACE("(%s, %s, %p, %lu)\n", debugstr_w(user_sid), debugstr_w(user_name), profile_path, cch_path);

    if (!user_sid || !user_name || !profile_path || !cch_path)
        return E_INVALIDARG;

    size = cch_path;
    if (!GetUserProfileDirectoryW(NULL, profile_path, &size))
        return HRESULT_FROM_WIN32(GetLastError());

    return S_OK;
}

BOOL WINAPI DeleteProfileW(LPCWSTR sid_string, LPCWSTR profile_path, LPCWSTR computer_name)
{
    TRACE("(%s, %s, %s)\n", debugstr_w(sid_string), debugstr_w(profile_path), debugstr_w(computer_name));
    if (!sid_string)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI DeleteProfileA(LPCSTR sid_string, LPCSTR profile_path, LPCSTR computer_name)
{
    TRACE("(%s, %s, %s)\n", debugstr_a(sid_string), debugstr_a(profile_path), debugstr_a(computer_name));
    if (!sid_string)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

DWORD WINAPI GetAppliedGPOListA(DWORD flags, LPCSTR machine_name, PSID sid_user, GUID *guid_ext,
                                PGROUP_POLICY_OBJECTA *gpo_list)
{
    TRACE("(%#lx, %s, %p, %s, %p)\n", flags, debugstr_a(machine_name), sid_user, debugstr_guid(guid_ext), gpo_list);
    if (gpo_list) *gpo_list = NULL;
    return ERROR_SUCCESS;
}

BOOL WINAPI GetGPOListW(HANDLE token, LPCWSTR name, LPCWSTR host_name, LPCWSTR computer_name,
                        DWORD flags, PGROUP_POLICY_OBJECTW *gpo_list)
{
    TRACE("(%p, %s, %s, %s, %#lx, %p)\n", token, debugstr_w(name), debugstr_w(host_name),
          debugstr_w(computer_name), flags, gpo_list);
    if (!gpo_list)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *gpo_list = NULL;
    return TRUE;
}

BOOL WINAPI GetGPOListA(HANDLE token, LPCSTR name, LPCSTR host_name, LPCSTR computer_name,
                        DWORD flags, PGROUP_POLICY_OBJECTA *gpo_list)
{
    TRACE("(%p, %s, %s, %s, %#lx, %p)\n", token, debugstr_a(name), debugstr_a(host_name),
          debugstr_a(computer_name), flags, gpo_list);
    if (!gpo_list)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *gpo_list = NULL;
    return TRUE;
}

BOOL WINAPI FreeGPOListW(PGROUP_POLICY_OBJECTW gpo_list)
{
    TRACE("(%p)\n", gpo_list);
    return TRUE;
}

BOOL WINAPI FreeGPOListA(PGROUP_POLICY_OBJECTA gpo_list)
{
    TRACE("(%p)\n", gpo_list);
    return TRUE;
}

BOOL WINAPI RefreshPolicy(BOOL machine)
{
    TRACE("(%d)\n", machine);
    return TRUE;
}

BOOL WINAPI RefreshPolicyEx(BOOL machine, DWORD options)
{
    TRACE("(%d, %#lx)\n", machine, options);
    return TRUE;
}

DWORD WINAPI ForceSyncFgPolicy(LPWSTR user_sid)
{
    TRACE("(%s)\n", debugstr_w(user_sid));
    return ERROR_SUCCESS;
}

BOOL WINAPI GenerateGPNotification(BOOL machine, LPCWSTR mgmt_product, DWORD mgmt_prop)
{
    TRACE("(%d, %s, %#lx)\n", machine, debugstr_w(mgmt_product), mgmt_prop);
    return TRUE;
}

DWORD WINAPI WaitForMachinePolicyForegroundProcessing(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI WaitForUserPolicyForegroundProcessing(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

BOOL WINAPI HasPolicyForegroundProcessingCompleted(BOOL machine, HANDLE user_token, BOOL *completed)
{
    TRACE("(%d, %p, %p)\n", machine, user_token, completed);
    if (!completed)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *completed = TRUE;
    return TRUE;
}

DWORD WINAPI GetNextFgPolicyRefreshInfo(LPWSTR user_sid, void *info)
{
    TRACE("(%s, %p)\n", debugstr_w(user_sid), info);
    if (!info) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI GetPreviousFgPolicyRefreshInfo(LPWSTR user_sid, void *info)
{
    TRACE("(%s, %p)\n", debugstr_w(user_sid), info);
    if (!info) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

BOOL WINAPI AreThereVisibleLogoffScripts(BOOL *visible)
{
    TRACE("(%p)\n", visible);
    if (visible) *visible = FALSE;
    return TRUE;
}

BOOL WINAPI AreThereVisibleShutdownScripts(BOOL *visible)
{
    TRACE("(%p)\n", visible);
    if (visible) *visible = FALSE;
    return TRUE;
}

DWORD WINAPI ProcessGroupPolicyCompleted(REFGUID ext_id, ULONG_PTR async_handle, DWORD status)
{
    TRACE("(%s, %Ix, %lu)\n", debugstr_guid(ext_id), async_handle, status);
    return ERROR_SUCCESS;
}

DWORD WINAPI ProcessGroupPolicyCompletedEx(REFGUID ext_id, ULONG_PTR async_handle, DWORD status, HRESULT rsop_status)
{
    TRACE("(%s, %Ix, %lu, %#lx)\n", debugstr_guid(ext_id), async_handle, status, rsop_status);
    return ERROR_SUCCESS;
}

BOOL WINAPI RsopLoggingEnabled(void)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI RsopAccessCheckByType(PSECURITY_DESCRIPTOR sd, PSID principal_sid, void *rsop_token,
                                     DWORD desired_access, POBJECT_TYPE_LIST obj_list, DWORD obj_list_len,
                                     PGENERIC_MAPPING generic_mapping, PPRIVILEGE_SET priv_set,
                                     LPDWORD priv_set_len, LPDWORD granted_access, LPBOOL access_status)
{
    if (granted_access) *granted_access = desired_access;
    if (access_status) *access_status = TRUE;
    return S_OK;
}

HRESULT WINAPI RsopFileAccessCheck(LPWSTR file_name, void *rsop_token, DWORD desired_access,
                                   LPDWORD granted_access, LPBOOL access_status)
{
    if (granted_access) *granted_access = desired_access;
    if (access_status) *access_status = TRUE;
    return S_OK;
}

HRESULT WINAPI RsopResetPolicySettingStatus(DWORD flags, void *services, void *setting_instance)
{
    return S_OK;
}

HRESULT WINAPI RsopSetPolicySettingStatus(DWORD flags, void *services, void *setting_instance,
                                          DWORD num_info, void *status_info)
{
    return S_OK;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (ppv) *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllRegisterServer(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllUnregisterServer(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI LoadProfileExtender(const WCHAR *name)
{
    FIXME("(%s) stub\n", debugstr_w(name));
    if (!name) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI UnloadProfileExtender(const WCHAR *name)
{
    FIXME("(%s) stub\n", debugstr_w(name));
    if (!name) return E_INVALIDARG;
    return S_OK;
}
