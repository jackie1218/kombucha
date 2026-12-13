/*
 * RASAPI32
 *
 * Copyright 1998,2001 Marcus Meissner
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
#include <stdio.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winnls.h"
#include "ras.h"
#include "raserror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ras);

#define MAX_PBK_ENTRIES 64
#define MAX_CUSTOM_AUTH 1024
#define MAX_EAP_DATA    1024

static CRITICAL_SECTION ras_cs;
static CRITICAL_SECTION_DEBUG ras_cs_debug =
{
    0, 0, &ras_cs,
    { &ras_cs_debug.ProcessLocksList, &ras_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": ras_cs") }
};
static CRITICAL_SECTION ras_cs = { &ras_cs_debug, -1, 0, 0, 0, 0 };

struct ras_pbk_entry
{
    BOOL in_use;
    WCHAR name[RAS_MaxEntryName + 1];
    RASENTRYW props;
    RASDIALPARAMSW dial_params;
    BOOL has_password;
    RASCREDENTIALSW creds;
    BOOL has_creds;
    BYTE custom_auth[MAX_CUSTOM_AUTH];
    DWORD custom_auth_len;
    BYTE eap_data[MAX_EAP_DATA];
    DWORD eap_data_len;
    RASSUBENTRYW subentry;
    BOOL has_subentry;
};

static struct ras_pbk_entry pbk_entries[MAX_PBK_ENTRIES];
static BOOL autodial_enabled = FALSE;
static DWORD autodial_attempts = 3;
static DWORD autodial_timeout = 30;
static BOOL shared_autodial = FALSE;

static int find_entry_locked(LPCWSTR name)
{
    unsigned int i;

    if (!name || !name[0])
        return -1;
    for (i = 0; i < MAX_PBK_ENTRIES; i++)
    {
        if (pbk_entries[i].in_use && !wcsicmp(pbk_entries[i].name, name))
            return (int)i;
    }
    return -1;
}

static int find_or_alloc_entry_locked(LPCWSTR name)
{
    int idx = find_entry_locked(name);
    unsigned int i;

    if (idx >= 0)
        return idx;
    for (i = 0; i < MAX_PBK_ENTRIES; i++)
    {
        if (!pbk_entries[i].in_use)
        {
            memset(&pbk_entries[i], 0, sizeof(pbk_entries[i]));
            pbk_entries[i].in_use = TRUE;
            wcsncpy(pbk_entries[i].name, name, RAS_MaxEntryName);
            pbk_entries[i].name[RAS_MaxEntryName] = 0;
            pbk_entries[i].props.dwSize = sizeof(RASENTRYW);
            pbk_entries[i].dial_params.dwSize = sizeof(RASDIALPARAMSW);
            pbk_entries[i].creds.dwSize = sizeof(RASCREDENTIALSW);
            return (int)i;
        }
    }
    return -1;
}

static BOOL is_valid_entry_name_w(LPCWSTR name)
{
    size_t len;

    if (!name || !name[0] || name[0] == '.')
        return FALSE;
    len = wcslen(name);
    if (len > RAS_MaxEntryName)
        return FALSE;
    return TRUE;
}

static void ansi_to_wide(LPCSTR src, WCHAR *dst, DWORD dst_chars)
{
    if (!dst || !dst_chars)
        return;
    if (!src)
    {
        dst[0] = 0;
        return;
    }
    MultiByteToWideChar(CP_ACP, 0, src, -1, dst, (int)dst_chars);
    dst[dst_chars - 1] = 0;
}

static void wide_to_ansi(LPCWSTR src, char *dst, DWORD dst_chars)
{
    if (!dst || !dst_chars)
        return;
    if (!src)
    {
        dst[0] = 0;
        return;
    }
    WideCharToMultiByte(CP_ACP, 0, src, -1, dst, (int)dst_chars, NULL, NULL);
    dst[dst_chars - 1] = 0;
}

DWORD WINAPI RasConnectionNotificationA(HRASCONN hrasconn, HANDLE hEvent, DWORD dwFlags)
{
    TRACE("(%p, %p, 0x%08lx)\n", hrasconn, hEvent, dwFlags);
    if (!hEvent)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasConnectionNotificationW(HRASCONN hrasconn, HANDLE hEvent, DWORD dwFlags)
{
    TRACE("(%p, %p, 0x%08lx)\n", hrasconn, hEvent, dwFlags);
    if (!hEvent)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasCreatePhonebookEntryA(HWND hwnd, LPCSTR lpszPhonebook)
{
    FIXME("(%p, %s) stub\n", hwnd, debugstr_a(lpszPhonebook));
    return ERROR_SUCCESS;
}

DWORD WINAPI RasCreatePhonebookEntryW(HWND hwnd, LPCWSTR lpszPhonebook)
{
    FIXME("(%p, %s) stub\n", hwnd, debugstr_w(lpszPhonebook));
    return ERROR_SUCCESS;
}

DWORD WINAPI RasEditPhonebookEntryA(HWND hwnd, LPCSTR lpszPhonebook, LPCSTR lpszEntryName)
{
    FIXME("(%p, %s, %s) stub\n", hwnd, debugstr_a(lpszPhonebook), debugstr_a(lpszEntryName));
    return ERROR_SUCCESS;
}

DWORD WINAPI RasEditPhonebookEntryW(HWND hwnd, LPCWSTR lpszPhonebook, LPCWSTR lpszEntryName)
{
    FIXME("(%p, %s, %s) stub\n", hwnd, debugstr_w(lpszPhonebook), debugstr_w(lpszEntryName));
    return ERROR_SUCCESS;
}

DWORD WINAPI RasDialA(LPRASDIALEXTENSIONS lpRasDialExtensions, LPCSTR lpszPhonebook,
                      LPRASDIALPARAMSA lpRasDialParams, DWORD dwNotifierType,
                      LPVOID lpvNotifier, LPHRASCONN lphRasConn)
{
    FIXME("(%p, %s, %p, 0x%08lx, %p, %p) stub\n", lpRasDialExtensions, debugstr_a(lpszPhonebook),
          lpRasDialParams, dwNotifierType, lpvNotifier, lphRasConn);
    if (!lpRasDialParams || !lphRasConn)
        return ERROR_INVALID_PARAMETER;
    *lphRasConn = NULL;
    return ERROR_NO_CONNECTION;
}

DWORD WINAPI RasDialW(LPRASDIALEXTENSIONS lpRasDialExtensions, LPCWSTR lpszPhonebook,
                      LPRASDIALPARAMSW lpRasDialParams, DWORD dwNotifierType,
                      LPVOID lpvNotifier, LPHRASCONN lphRasConn)
{
    FIXME("(%p, %s, %p, 0x%08lx, %p, %p) stub\n", lpRasDialExtensions, debugstr_w(lpszPhonebook),
          lpRasDialParams, dwNotifierType, lpvNotifier, lphRasConn);
    if (!lpRasDialParams || !lphRasConn)
        return ERROR_INVALID_PARAMETER;
    *lphRasConn = NULL;
    return ERROR_NO_CONNECTION;
}

DWORD WINAPI RasEnumConnectionsA(LPRASCONNA rca, LPDWORD lpcb, LPDWORD lpcConnections)
{
    TRACE("(%p, %p, %p)\n", rca, lpcb, lpcConnections);
    if (!lpcb || !lpcConnections)
        return ERROR_INVALID_PARAMETER;
    *lpcb = 0;
    *lpcConnections = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasEnumConnectionsW(LPRASCONNW rcw, LPDWORD lpcb, LPDWORD lpcConnections)
{
    TRACE("(%p, %p, %p)\n", rcw, lpcb, lpcConnections);
    if (!lpcb || !lpcConnections)
        return ERROR_INVALID_PARAMETER;
    *lpcb = 0;
    *lpcConnections = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasEnumEntriesW(LPCWSTR reserved, LPCWSTR phonebook, LPRASENTRYNAMEW entries,
                             LPDWORD lpcb, LPDWORD lpcEntries)
{
    unsigned int i;
    DWORD count = 0, needed;

    TRACE("(%s, %s, %p, %p, %p)\n", debugstr_w(reserved), debugstr_w(phonebook), entries, lpcb, lpcEntries);

    if (!lpcb || !lpcEntries)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&ras_cs);
    for (i = 0; i < MAX_PBK_ENTRIES; i++)
    {
        if (pbk_entries[i].in_use)
            count++;
    }
    needed = count * sizeof(RASENTRYNAMEW);
    if (count && (!entries || *lpcb < needed))
    {
        *lpcb = needed;
        *lpcEntries = count;
        LeaveCriticalSection(&ras_cs);
        return ERROR_BUFFER_TOO_SMALL;
    }
    count = 0;
    for (i = 0; i < MAX_PBK_ENTRIES; i++)
    {
        if (pbk_entries[i].in_use)
        {
            entries[count].dwSize = sizeof(RASENTRYNAMEW);
            wcscpy(entries[count].szEntryName, pbk_entries[i].name);
            count++;
        }
    }
    *lpcb = needed;
    *lpcEntries = count;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasEnumEntriesA(LPCSTR reserved, LPCSTR phonebook, LPRASENTRYNAMEA entries,
                             LPDWORD lpcb, LPDWORD lpcEntries)
{
    unsigned int i;
    DWORD count = 0, needed;

    TRACE("(%s, %s, %p, %p, %p)\n", debugstr_a(reserved), debugstr_a(phonebook), entries, lpcb, lpcEntries);

    if (!lpcb || !lpcEntries)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&ras_cs);
    for (i = 0; i < MAX_PBK_ENTRIES; i++)
    {
        if (pbk_entries[i].in_use)
            count++;
    }
    needed = count * sizeof(RASENTRYNAMEA);
    if (count && (!entries || *lpcb < needed))
    {
        *lpcb = needed;
        *lpcEntries = count;
        LeaveCriticalSection(&ras_cs);
        return ERROR_BUFFER_TOO_SMALL;
    }
    count = 0;
    for (i = 0; i < MAX_PBK_ENTRIES; i++)
    {
        if (pbk_entries[i].in_use)
        {
            entries[count].dwSize = sizeof(RASENTRYNAMEA);
            wide_to_ansi(pbk_entries[i].name, entries[count].szEntryName, ARRAY_SIZE(entries[count].szEntryName));
            count++;
        }
    }
    *lpcb = needed;
    *lpcEntries = count;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetConnectStatusA(HRASCONN hrasconn, LPRASCONNSTATUSA lprasconnstatus)
{
    TRACE("(%p, %p)\n", hrasconn, lprasconnstatus);
    if (!lprasconnstatus)
        return ERROR_INVALID_PARAMETER;
    if (!hrasconn)
        return ERROR_INVALID_HANDLE;
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasGetConnectStatusW(HRASCONN hrasconn, LPRASCONNSTATUSW lprasconnstatus)
{
    TRACE("(%p, %p)\n", hrasconn, lprasconnstatus);
    if (!lprasconnstatus)
        return ERROR_INVALID_PARAMETER;
    if (!hrasconn)
        return ERROR_INVALID_HANDLE;
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasHangUpA(HRASCONN hrasconn)
{
    TRACE("(%p)\n", hrasconn);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasHangUpW(HRASCONN hrasconn)
{
    TRACE("(%p)\n", hrasconn);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasDeleteEntryW(LPCWSTR phonebook, LPCWSTR entry)
{
    int idx;

    TRACE("(%s, %s)\n", debugstr_w(phonebook), debugstr_w(entry));
    if (!entry || !entry[0])
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&ras_cs);
    idx = find_entry_locked(entry);
    if (idx < 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_CANNOT_FIND_PHONEBOOK_ENTRY;
    }
    memset(&pbk_entries[idx], 0, sizeof(pbk_entries[idx]));
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasDeleteEntryA(LPCSTR phonebook, LPCSTR entry)
{
    WCHAR entry_w[RAS_MaxEntryName + 1];

    if (!entry || !entry[0])
        return ERROR_INVALID_PARAMETER;
    ansi_to_wide(entry, entry_w, ARRAY_SIZE(entry_w));
    return RasDeleteEntryW(NULL, entry_w);
}

DWORD WINAPI RasRenameEntryW(LPCWSTR phonebook, LPCWSTR old_entry, LPCWSTR new_entry)
{
    int idx;

    TRACE("(%s, %s, %s)\n", debugstr_w(phonebook), debugstr_w(old_entry), debugstr_w(new_entry));
    if (!is_valid_entry_name_w(old_entry) || !is_valid_entry_name_w(new_entry))
        return ERROR_INVALID_NAME;

    EnterCriticalSection(&ras_cs);
    idx = find_entry_locked(old_entry);
    if (idx < 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_CANNOT_FIND_PHONEBOOK_ENTRY;
    }
    if (find_entry_locked(new_entry) >= 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_ALREADY_EXISTS;
    }
    wcsncpy(pbk_entries[idx].name, new_entry, RAS_MaxEntryName);
    pbk_entries[idx].name[RAS_MaxEntryName] = 0;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasRenameEntryA(LPCSTR phonebook, LPCSTR old_entry, LPCSTR new_entry)
{
    WCHAR old_w[RAS_MaxEntryName + 1], new_w[RAS_MaxEntryName + 1];

    if (!old_entry || !new_entry)
        return ERROR_INVALID_NAME;
    ansi_to_wide(old_entry, old_w, ARRAY_SIZE(old_w));
    ansi_to_wide(new_entry, new_w, ARRAY_SIZE(new_w));
    return RasRenameEntryW(NULL, old_w, new_w);
}

DWORD WINAPI RasValidateEntryNameW(LPCWSTR phonebook, LPCWSTR entry)
{
    TRACE("(%s, %s)\n", debugstr_w(phonebook), debugstr_w(entry));
    if (!is_valid_entry_name_w(entry))
        return ERROR_INVALID_NAME;
    EnterCriticalSection(&ras_cs);
    if (find_entry_locked(entry) >= 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_ALREADY_EXISTS;
    }
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasValidateEntryNameA(LPCSTR phonebook, LPCSTR entry)
{
    WCHAR entry_w[RAS_MaxEntryName + 1];

    if (!entry)
        return ERROR_INVALID_NAME;
    ansi_to_wide(entry, entry_w, ARRAY_SIZE(entry_w));
    return RasValidateEntryNameW(NULL, entry_w);
}

DWORD WINAPI RasSetEntryPropertiesW(LPCWSTR phonebook, LPCWSTR entry, LPRASENTRYW ras_entry,
                                    DWORD entry_size, LPBYTE dev_info, DWORD dev_info_size)
{
    int idx;
    DWORD copy_size;

    TRACE("(%s, %s, %p, %lu, %p, %lu)\n", debugstr_w(phonebook), debugstr_w(entry),
          ras_entry, entry_size, dev_info, dev_info_size);

    if (!is_valid_entry_name_w(entry))
        return ERROR_INVALID_NAME;
    if (!ras_entry || !entry_size)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&ras_cs);
    idx = find_or_alloc_entry_locked(entry);
    if (idx < 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    copy_size = entry_size < sizeof(RASENTRYW) ? entry_size : sizeof(RASENTRYW);
    memcpy(&pbk_entries[idx].props, ras_entry, copy_size);
    pbk_entries[idx].props.dwSize = sizeof(RASENTRYW);
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetEntryPropertiesA(LPCSTR phonebook, LPCSTR entry, LPRASENTRYA ras_entry,
                                    DWORD entry_size, LPBYTE dev_info, DWORD dev_info_size)
{
    WCHAR entry_w[RAS_MaxEntryName + 1];
    RASENTRYW props_w;

    TRACE("(%s, %s, %p, %lu, %p, %lu)\n", debugstr_a(phonebook), debugstr_a(entry),
          ras_entry, entry_size, dev_info, dev_info_size);

    if (!entry || !ras_entry || !entry_size)
        return ERROR_INVALID_PARAMETER;

    ansi_to_wide(entry, entry_w, ARRAY_SIZE(entry_w));
    memset(&props_w, 0, sizeof(props_w));
    props_w.dwSize = sizeof(props_w);
    props_w.dwfOptions = ras_entry->dwfOptions;
    props_w.dwCountryID = ras_entry->dwCountryID;
    props_w.dwCountryCode = ras_entry->dwCountryCode;
    ansi_to_wide(ras_entry->szAreaCode, props_w.szAreaCode, ARRAY_SIZE(props_w.szAreaCode));
    ansi_to_wide(ras_entry->szLocalPhoneNumber, props_w.szLocalPhoneNumber, ARRAY_SIZE(props_w.szLocalPhoneNumber));
    ansi_to_wide(ras_entry->szDeviceType, props_w.szDeviceType, ARRAY_SIZE(props_w.szDeviceType));
    ansi_to_wide(ras_entry->szDeviceName, props_w.szDeviceName, ARRAY_SIZE(props_w.szDeviceName));
    return RasSetEntryPropertiesW(NULL, entry_w, &props_w, sizeof(props_w), dev_info, dev_info_size);
}

DWORD WINAPI RasGetEntryPropertiesW(LPCWSTR phonebook, LPCWSTR entry, LPRASENTRYW ras_entry,
                                    LPDWORD entry_size, LPBYTE dev_info, LPDWORD dev_info_size)
{
    int idx;
    DWORD copy_size;

    TRACE("(%s, %s, %p, %p, %p, %p)\n", debugstr_w(phonebook), debugstr_w(entry),
          ras_entry, entry_size, dev_info, dev_info_size);

    if (!entry_size)
        return ERROR_INVALID_PARAMETER;

    if (!ras_entry || *entry_size < sizeof(RASENTRYW))
    {
        *entry_size = sizeof(RASENTRYW);
        if (dev_info_size) *dev_info_size = 0;
        return ERROR_BUFFER_TOO_SMALL;
    }

    if (!entry || !entry[0])
    {
        memset(ras_entry, 0, sizeof(RASENTRYW));
        ras_entry->dwSize = sizeof(RASENTRYW);
        *entry_size = sizeof(RASENTRYW);
        if (dev_info_size) *dev_info_size = 0;
        return ERROR_SUCCESS;
    }

    EnterCriticalSection(&ras_cs);
    idx = find_entry_locked(entry);
    if (idx < 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_CANNOT_FIND_PHONEBOOK_ENTRY;
    }
    copy_size = *entry_size < sizeof(RASENTRYW) ? *entry_size : sizeof(RASENTRYW);
    memcpy(ras_entry, &pbk_entries[idx].props, copy_size);
    *entry_size = sizeof(RASENTRYW);
    if (dev_info_size) *dev_info_size = 0;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetEntryPropertiesA(LPCSTR phonebook, LPCSTR entry, LPRASENTRYA ras_entry,
                                    LPDWORD entry_size, LPBYTE dev_info, LPDWORD dev_info_size)
{
    WCHAR entry_w[RAS_MaxEntryName + 1];
    RASENTRYW props_w;
    DWORD size_w = sizeof(props_w);
    DWORD ret;

    TRACE("(%s, %s, %p, %p, %p, %p)\n", debugstr_a(phonebook), debugstr_a(entry),
          ras_entry, entry_size, dev_info, dev_info_size);

    if (!entry_size)
        return ERROR_INVALID_PARAMETER;

    if (!ras_entry || *entry_size < sizeof(RASENTRYA))
    {
        *entry_size = sizeof(RASENTRYA);
        if (dev_info_size) *dev_info_size = 0;
        return ERROR_BUFFER_TOO_SMALL;
    }

    if (entry)
        ansi_to_wide(entry, entry_w, ARRAY_SIZE(entry_w));
    else
        entry_w[0] = 0;

    props_w.dwSize = sizeof(props_w);
    ret = RasGetEntryPropertiesW(NULL, entry ? entry_w : NULL, &props_w, &size_w, dev_info, dev_info_size);
    if (ret != ERROR_SUCCESS)
        return ret;

    memset(ras_entry, 0, sizeof(RASENTRYA));
    ras_entry->dwSize = sizeof(RASENTRYA);
    ras_entry->dwfOptions = props_w.dwfOptions;
    ras_entry->dwCountryID = props_w.dwCountryID;
    ras_entry->dwCountryCode = props_w.dwCountryCode;
    wide_to_ansi(props_w.szAreaCode, ras_entry->szAreaCode, ARRAY_SIZE(ras_entry->szAreaCode));
    wide_to_ansi(props_w.szLocalPhoneNumber, ras_entry->szLocalPhoneNumber, ARRAY_SIZE(ras_entry->szLocalPhoneNumber));
    wide_to_ansi(props_w.szDeviceType, ras_entry->szDeviceType, ARRAY_SIZE(ras_entry->szDeviceType));
    wide_to_ansi(props_w.szDeviceName, ras_entry->szDeviceName, ARRAY_SIZE(ras_entry->szDeviceName));
    *entry_size = sizeof(RASENTRYA);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetEntryDialParamsW(LPCWSTR phonebook, LPRASDIALPARAMSW params, BOOL remove_password)
{
    int idx;

    TRACE("(%s, %p, %d)\n", debugstr_w(phonebook), params, remove_password);
    if (!params)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&ras_cs);
    idx = find_or_alloc_entry_locked(params->szEntryName);
    if (idx < 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    pbk_entries[idx].dial_params = *params;
    if (remove_password)
    {
        pbk_entries[idx].dial_params.szPassword[0] = 0;
        pbk_entries[idx].has_password = FALSE;
    }
    else
    {
        pbk_entries[idx].has_password = params->szPassword[0] != 0;
    }
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetEntryDialParamsA(LPCSTR phonebook, LPRASDIALPARAMSA params, BOOL remove_password)
{
    RASDIALPARAMSW pw;

    if (!params)
        return ERROR_INVALID_PARAMETER;
    memset(&pw, 0, sizeof(pw));
    pw.dwSize = sizeof(pw);
    ansi_to_wide(params->szEntryName, pw.szEntryName, ARRAY_SIZE(pw.szEntryName));
    ansi_to_wide(params->szPhoneNumber, pw.szPhoneNumber, ARRAY_SIZE(pw.szPhoneNumber));
    ansi_to_wide(params->szCallbackNumber, pw.szCallbackNumber, ARRAY_SIZE(pw.szCallbackNumber));
    ansi_to_wide(params->szUserName, pw.szUserName, ARRAY_SIZE(pw.szUserName));
    ansi_to_wide(params->szPassword, pw.szPassword, ARRAY_SIZE(pw.szPassword));
    ansi_to_wide(params->szDomain, pw.szDomain, ARRAY_SIZE(pw.szDomain));
    return RasSetEntryDialParamsW(NULL, &pw, remove_password);
}

DWORD WINAPI RasGetEntryDialParamsW(LPCWSTR phonebook, LPRASDIALPARAMSW params, LPBOOL has_password)
{
    int idx;

    TRACE("(%s, %p, %p)\n", debugstr_w(phonebook), params, has_password);
    if (!params || !has_password)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&ras_cs);
    idx = find_entry_locked(params->szEntryName);
    if (idx < 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_CANNOT_FIND_PHONEBOOK_ENTRY;
    }
    *params = pbk_entries[idx].dial_params;
    *has_password = pbk_entries[idx].has_password;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetEntryDialParamsA(LPCSTR phonebook, LPRASDIALPARAMSA params, LPBOOL has_password)
{
    RASDIALPARAMSW pw;
    DWORD ret;

    if (!params || !has_password)
        return ERROR_INVALID_PARAMETER;
    memset(&pw, 0, sizeof(pw));
    pw.dwSize = sizeof(pw);
    ansi_to_wide(params->szEntryName, pw.szEntryName, ARRAY_SIZE(pw.szEntryName));
    ret = RasGetEntryDialParamsW(NULL, &pw, has_password);
    if (ret != ERROR_SUCCESS)
        return ret;
    wide_to_ansi(pw.szPhoneNumber, params->szPhoneNumber, ARRAY_SIZE(params->szPhoneNumber));
    wide_to_ansi(pw.szCallbackNumber, params->szCallbackNumber, ARRAY_SIZE(params->szCallbackNumber));
    wide_to_ansi(pw.szUserName, params->szUserName, ARRAY_SIZE(params->szUserName));
    wide_to_ansi(pw.szPassword, params->szPassword, ARRAY_SIZE(params->szPassword));
    wide_to_ansi(pw.szDomain, params->szDomain, ARRAY_SIZE(params->szDomain));
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetCredentialsW(LPCWSTR phonebook, LPCWSTR entry, LPRASCREDENTIALSW credentials, BOOL clear)
{
    int idx;

    TRACE("(%s, %s, %p, %d)\n", debugstr_w(phonebook), debugstr_w(entry), credentials, clear);
    if (!entry || !credentials)
        return ERROR_INVALID_PARAMETER;
    if (credentials->dwSize != sizeof(RASCREDENTIALSW))
        return ERROR_INVALID_SIZE;

    EnterCriticalSection(&ras_cs);
    idx = find_or_alloc_entry_locked(entry);
    if (idx < 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    if (clear)
    {
        memset(&pbk_entries[idx].creds, 0, sizeof(pbk_entries[idx].creds));
        pbk_entries[idx].creds.dwSize = sizeof(RASCREDENTIALSW);
        pbk_entries[idx].has_creds = FALSE;
    }
    else
    {
        pbk_entries[idx].creds = *credentials;
        pbk_entries[idx].has_creds = TRUE;
    }
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetCredentialsA(LPCSTR phonebook, LPCSTR entry, LPRASCREDENTIALSA credentials, BOOL clear)
{
    WCHAR entry_w[RAS_MaxEntryName + 1];
    RASCREDENTIALSW cw;

    if (!entry || !credentials)
        return ERROR_INVALID_PARAMETER;
    if (credentials->dwSize != sizeof(RASCREDENTIALSA))
        return ERROR_INVALID_SIZE;

    ansi_to_wide(entry, entry_w, ARRAY_SIZE(entry_w));
    memset(&cw, 0, sizeof(cw));
    cw.dwSize = sizeof(cw);
    cw.dwMask = credentials->dwMask;
    ansi_to_wide(credentials->szUserName, cw.szUserName, ARRAY_SIZE(cw.szUserName));
    ansi_to_wide(credentials->szPassword, cw.szPassword, ARRAY_SIZE(cw.szPassword));
    ansi_to_wide(credentials->szDomain, cw.szDomain, ARRAY_SIZE(cw.szDomain));
    return RasSetCredentialsW(NULL, entry_w, &cw, clear);
}

DWORD WINAPI RasGetCredentialsW(LPCWSTR phonebook, LPCWSTR entry, LPRASCREDENTIALSW credentials)
{
    int idx;

    TRACE("(%s, %s, %p)\n", debugstr_w(phonebook), debugstr_w(entry), credentials);
    if (!entry || !credentials)
        return ERROR_INVALID_PARAMETER;
    if (credentials->dwSize != sizeof(RASCREDENTIALSW))
        return ERROR_INVALID_SIZE;

    EnterCriticalSection(&ras_cs);
    idx = find_entry_locked(entry);
    if (idx < 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_CANNOT_FIND_PHONEBOOK_ENTRY;
    }
    if (pbk_entries[idx].has_creds)
    {
        DWORD mask = credentials->dwMask;
        *credentials = pbk_entries[idx].creds;
        credentials->dwMask &= mask;
    }
    else
    {
        credentials->dwMask = 0;
        credentials->szUserName[0] = 0;
        credentials->szPassword[0] = 0;
        credentials->szDomain[0] = 0;
    }
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetCredentialsA(LPCSTR phonebook, LPCSTR entry, LPRASCREDENTIALSA credentials)
{
    WCHAR entry_w[RAS_MaxEntryName + 1];
    RASCREDENTIALSW cw;
    DWORD ret;

    if (!entry || !credentials)
        return ERROR_INVALID_PARAMETER;
    if (credentials->dwSize != sizeof(RASCREDENTIALSA))
        return ERROR_INVALID_SIZE;

    ansi_to_wide(entry, entry_w, ARRAY_SIZE(entry_w));
    memset(&cw, 0, sizeof(cw));
    cw.dwSize = sizeof(cw);
    cw.dwMask = credentials->dwMask;
    ret = RasGetCredentialsW(NULL, entry_w, &cw);
    if (ret != ERROR_SUCCESS)
        return ret;
    credentials->dwMask = cw.dwMask;
    wide_to_ansi(cw.szUserName, credentials->szUserName, ARRAY_SIZE(credentials->szUserName));
    wide_to_ansi(cw.szPassword, credentials->szPassword, ARRAY_SIZE(credentials->szPassword));
    wide_to_ansi(cw.szDomain, credentials->szDomain, ARRAY_SIZE(credentials->szDomain));
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetCustomAuthDataW(const WCHAR *phonebook, const WCHAR *entry, BYTE *authdata, DWORD size)
{
    int idx;

    TRACE("(%s, %s, %p, %lu)\n", debugstr_w(phonebook), debugstr_w(entry), authdata, size);
    if (!entry || (size && !authdata) || size > MAX_CUSTOM_AUTH)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&ras_cs);
    idx = find_or_alloc_entry_locked(entry);
    if (idx < 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    if (size)
        memcpy(pbk_entries[idx].custom_auth, authdata, size);
    pbk_entries[idx].custom_auth_len = size;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetCustomAuthDataA(const char *phonebook, const char *entry, BYTE *authdata, DWORD size)
{
    WCHAR entry_w[RAS_MaxEntryName + 1];

    if (!entry)
        return ERROR_INVALID_PARAMETER;
    ansi_to_wide(entry, entry_w, ARRAY_SIZE(entry_w));
    return RasSetCustomAuthDataW(NULL, entry_w, authdata, size);
}

DWORD WINAPI RasGetCustomAuthDataW(LPCWSTR phonebook, LPCWSTR entry, BYTE *authdata, DWORD *size)
{
    int idx;

    TRACE("(%s, %s, %p, %p)\n", debugstr_w(phonebook), debugstr_w(entry), authdata, size);
    if (!entry || !size)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&ras_cs);
    idx = find_entry_locked(entry);
    if (idx < 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_CANNOT_FIND_PHONEBOOK_ENTRY;
    }
    if (pbk_entries[idx].custom_auth_len && (!authdata || *size < pbk_entries[idx].custom_auth_len))
    {
        *size = pbk_entries[idx].custom_auth_len;
        LeaveCriticalSection(&ras_cs);
        return ERROR_BUFFER_TOO_SMALL;
    }
    if (pbk_entries[idx].custom_auth_len)
        memcpy(authdata, pbk_entries[idx].custom_auth, pbk_entries[idx].custom_auth_len);
    *size = pbk_entries[idx].custom_auth_len;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetCustomAuthDataA(LPCSTR phonebook, LPCSTR entry, BYTE *authdata, DWORD *size)
{
    WCHAR entry_w[RAS_MaxEntryName + 1];

    if (!entry)
        return ERROR_INVALID_PARAMETER;
    ansi_to_wide(entry, entry_w, ARRAY_SIZE(entry_w));
    return RasGetCustomAuthDataW(NULL, entry_w, authdata, size);
}

DWORD WINAPI RasSetEapUserDataW(HANDLE hToken, LPCWSTR phonebook, LPCWSTR entry, BYTE *data, DWORD size)
{
    int idx;

    TRACE("(%p, %s, %s, %p, %lu)\n", hToken, debugstr_w(phonebook), debugstr_w(entry), data, size);
    if (!entry || (size && !data) || size > MAX_EAP_DATA)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&ras_cs);
    idx = find_or_alloc_entry_locked(entry);
    if (idx < 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    if (size)
        memcpy(pbk_entries[idx].eap_data, data, size);
    pbk_entries[idx].eap_data_len = size;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetEapUserDataA(HANDLE hToken, LPCSTR phonebook, LPCSTR entry, BYTE *data, DWORD size)
{
    WCHAR entry_w[RAS_MaxEntryName + 1];

    if (!entry)
        return ERROR_INVALID_PARAMETER;
    ansi_to_wide(entry, entry_w, ARRAY_SIZE(entry_w));
    return RasSetEapUserDataW(hToken, NULL, entry_w, data, size);
}

DWORD WINAPI RasSetEapUserDataWEx(HANDLE hToken, LPCWSTR phonebook, LPCWSTR entry, BYTE *data, DWORD size, DWORD flags)
{
    return RasSetEapUserDataW(hToken, phonebook, entry, data, size);
}

DWORD WINAPI RasSetEapUserDataAEx(HANDLE hToken, LPCSTR phonebook, LPCSTR entry, BYTE *data, DWORD size, DWORD flags)
{
    return RasSetEapUserDataA(hToken, phonebook, entry, data, size);
}

DWORD WINAPI RasGetEapUserDataW(HANDLE hToken, LPCWSTR phonebook, LPCWSTR entry, BYTE *data, DWORD *size)
{
    int idx;

    TRACE("(%p, %s, %s, %p, %p)\n", hToken, debugstr_w(phonebook), debugstr_w(entry), data, size);
    if (!entry || !size)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&ras_cs);
    idx = find_entry_locked(entry);
    if (idx < 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_CANNOT_FIND_PHONEBOOK_ENTRY;
    }
    if (pbk_entries[idx].eap_data_len && (!data || *size < pbk_entries[idx].eap_data_len))
    {
        *size = pbk_entries[idx].eap_data_len;
        LeaveCriticalSection(&ras_cs);
        return ERROR_BUFFER_TOO_SMALL;
    }
    if (pbk_entries[idx].eap_data_len)
        memcpy(data, pbk_entries[idx].eap_data, pbk_entries[idx].eap_data_len);
    *size = pbk_entries[idx].eap_data_len;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetEapUserDataA(HANDLE hToken, LPCSTR phonebook, LPCSTR entry, BYTE *data, DWORD *size)
{
    WCHAR entry_w[RAS_MaxEntryName + 1];

    if (!entry)
        return ERROR_INVALID_PARAMETER;
    ansi_to_wide(entry, entry_w, ARRAY_SIZE(entry_w));
    return RasGetEapUserDataW(hToken, NULL, entry_w, data, size);
}

DWORD WINAPI RasGetEapUserIdentityW(LPCWSTR phonebook, LPCWSTR entry, DWORD flags, HWND hwnd,
                                    LPRASEAPUSERIDENTITYW *identity)
{
    LPRASEAPUSERIDENTITYW id;

    TRACE("(%s, %s, 0x%lx, %p, %p)\n", debugstr_w(phonebook), debugstr_w(entry), flags, hwnd, identity);
    if (!entry || !identity)
        return ERROR_INVALID_PARAMETER;

    id = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*id));
    if (!id)
        return ERROR_NOT_ENOUGH_MEMORY;
    *identity = id;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetEapUserIdentityA(LPCSTR phonebook, LPCSTR entry, DWORD flags, HWND hwnd,
                                    LPRASEAPUSERIDENTITYA *identity)
{
    LPRASEAPUSERIDENTITYA id;

    TRACE("(%s, %s, 0x%lx, %p, %p)\n", debugstr_a(phonebook), debugstr_a(entry), flags, hwnd, identity);
    if (!entry || !identity)
        return ERROR_INVALID_PARAMETER;

    id = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*id));
    if (!id)
        return ERROR_NOT_ENOUGH_MEMORY;
    *identity = id;
    return ERROR_SUCCESS;
}

void WINAPI RasFreeEapUserIdentityW(LPRASEAPUSERIDENTITYW identity)
{
    TRACE("(%p)\n", identity);
    if (identity)
        HeapFree(GetProcessHeap(), 0, identity);
}

void WINAPI RasFreeEapUserIdentityA(LPRASEAPUSERIDENTITYA identity)
{
    TRACE("(%p)\n", identity);
    if (identity)
        HeapFree(GetProcessHeap(), 0, identity);
}

DWORD WINAPI RasDeleteSubEntryW(LPCWSTR phonebook, LPCWSTR entry, DWORD subentry_id)
{
    int idx;

    TRACE("(%s, %s, %lu)\n", debugstr_w(phonebook), debugstr_w(entry), subentry_id);
    if (!entry)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&ras_cs);
    idx = find_entry_locked(entry);
    if (idx < 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_CANNOT_FIND_PHONEBOOK_ENTRY;
    }
    pbk_entries[idx].has_subentry = FALSE;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasDeleteSubEntryA(LPCSTR phonebook, LPCSTR entry, DWORD subentry_id)
{
    WCHAR entry_w[RAS_MaxEntryName + 1];
    if (!entry) return ERROR_INVALID_PARAMETER;
    ansi_to_wide(entry, entry_w, ARRAY_SIZE(entry_w));
    return RasDeleteSubEntryW(NULL, entry_w, subentry_id);
}

DWORD WINAPI RasSetSubEntryPropertiesW(LPCWSTR phonebook, LPCWSTR entry, DWORD subentry_id,
                                       LPRASSUBENTRYW subentry, DWORD subentry_size,
                                       LPBYTE dev_config, DWORD dev_config_size)
{
    int idx;

    TRACE("(%s, %s, %lu, %p, %lu, %p, %lu)\n", debugstr_w(phonebook), debugstr_w(entry),
          subentry_id, subentry, subentry_size, dev_config, dev_config_size);
    if (!entry || !subentry)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&ras_cs);
    idx = find_or_alloc_entry_locked(entry);
    if (idx < 0)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    pbk_entries[idx].subentry = *subentry;
    pbk_entries[idx].has_subentry = TRUE;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetSubEntryPropertiesA(LPCSTR phonebook, LPCSTR entry, DWORD subentry_id,
                                       LPRASSUBENTRYA subentry, DWORD subentry_size,
                                       LPBYTE dev_config, DWORD dev_config_size)
{
    WCHAR entry_w[RAS_MaxEntryName + 1];
    RASSUBENTRYW sw;

    if (!entry || !subentry)
        return ERROR_INVALID_PARAMETER;
    ansi_to_wide(entry, entry_w, ARRAY_SIZE(entry_w));
    memset(&sw, 0, sizeof(sw));
    sw.dwSize = sizeof(sw);
    sw.dwfFlags = subentry->dwfFlags;
    ansi_to_wide(subentry->szDeviceType, sw.szDeviceType, ARRAY_SIZE(sw.szDeviceType));
    ansi_to_wide(subentry->szDeviceName, sw.szDeviceName, ARRAY_SIZE(sw.szDeviceName));
    ansi_to_wide(subentry->szLocalPhoneNumber, sw.szLocalPhoneNumber, ARRAY_SIZE(sw.szLocalPhoneNumber));
    return RasSetSubEntryPropertiesW(NULL, entry_w, subentry_id, &sw, sizeof(sw), dev_config, dev_config_size);
}

DWORD WINAPI RasGetSubEntryPropertiesW(LPCWSTR phonebook, LPCWSTR entry, DWORD subentry_id,
                                       LPRASSUBENTRYW subentry, LPDWORD subentry_size,
                                       LPBYTE dev_config, LPDWORD dev_config_size)
{
    int idx;

    TRACE("(%s, %s, %lu, %p, %p, %p, %p)\n", debugstr_w(phonebook), debugstr_w(entry),
          subentry_id, subentry, subentry_size, dev_config, dev_config_size);
    if (!entry || !subentry_size)
        return ERROR_INVALID_PARAMETER;
    if (!subentry || *subentry_size < sizeof(RASSUBENTRYW))
    {
        *subentry_size = sizeof(RASSUBENTRYW);
        if (dev_config_size) *dev_config_size = 0;
        return ERROR_BUFFER_TOO_SMALL;
    }

    EnterCriticalSection(&ras_cs);
    idx = find_entry_locked(entry);
    if (idx < 0 || !pbk_entries[idx].has_subentry)
    {
        LeaveCriticalSection(&ras_cs);
        return ERROR_CANNOT_FIND_PHONEBOOK_ENTRY;
    }
    *subentry = pbk_entries[idx].subentry;
    *subentry_size = sizeof(RASSUBENTRYW);
    if (dev_config_size) *dev_config_size = 0;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetSubEntryPropertiesA(LPCSTR phonebook, LPCSTR entry, DWORD subentry_id,
                                       LPRASSUBENTRYA subentry, LPDWORD subentry_size,
                                       LPBYTE dev_config, LPDWORD dev_config_size)
{
    WCHAR entry_w[RAS_MaxEntryName + 1];
    RASSUBENTRYW sw;
    DWORD sz_w = sizeof(sw);
    DWORD ret;

    if (!entry || !subentry_size)
        return ERROR_INVALID_PARAMETER;
    if (!subentry || *subentry_size < sizeof(RASSUBENTRYA))
    {
        *subentry_size = sizeof(RASSUBENTRYA);
        if (dev_config_size) *dev_config_size = 0;
        return ERROR_BUFFER_TOO_SMALL;
    }

    ansi_to_wide(entry, entry_w, ARRAY_SIZE(entry_w));
    sw.dwSize = sizeof(sw);
    ret = RasGetSubEntryPropertiesW(NULL, entry_w, subentry_id, &sw, &sz_w, dev_config, dev_config_size);
    if (ret != ERROR_SUCCESS)
        return ret;
    memset(subentry, 0, sizeof(RASSUBENTRYA));
    subentry->dwSize = sizeof(RASSUBENTRYA);
    subentry->dwfFlags = sw.dwfFlags;
    wide_to_ansi(sw.szDeviceType, subentry->szDeviceType, ARRAY_SIZE(subentry->szDeviceType));
    wide_to_ansi(sw.szDeviceName, subentry->szDeviceName, ARRAY_SIZE(subentry->szDeviceName));
    wide_to_ansi(sw.szLocalPhoneNumber, subentry->szLocalPhoneNumber, ARRAY_SIZE(subentry->szLocalPhoneNumber));
    *subentry_size = sizeof(RASSUBENTRYA);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetSubEntryHandleW(HRASCONN hrasconn, DWORD subentry_id, LPHRASCONN sub_conn)
{
    if (!sub_conn) return ERROR_INVALID_PARAMETER;
    *sub_conn = NULL;
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasGetSubEntryHandleA(HRASCONN hrasconn, DWORD subentry_id, LPHRASCONN sub_conn)
{
    return RasGetSubEntryHandleW(hrasconn, subentry_id, sub_conn);
}

/* Devices */

DWORD WINAPI RasEnumDevicesA(LPRASDEVINFOA lpRasDevinfo, LPDWORD lpcb, LPDWORD lpcDevices)
{
    if (!lpcb || !lpcDevices)
        return ERROR_INVALID_PARAMETER;

    TRACE("(%p, %p, %p)\n", lpRasDevinfo, lpcb, lpcDevices);

    if (lpRasDevinfo && lpRasDevinfo->dwSize != sizeof(RASDEVINFOA))
        return ERROR_INVALID_SIZE;

    *lpcDevices = 1;

    if (!lpRasDevinfo || (*lpcb < sizeof(RASDEVINFOA)))
    {
        *lpcb = sizeof(RASDEVINFOA);
        return ERROR_BUFFER_TOO_SMALL;
    }
    strcpy(lpRasDevinfo->szDeviceType, RASDT_Modem);
    strcpy(lpRasDevinfo->szDeviceName, "WINE virtmodem");
    return ERROR_SUCCESS;
}

DWORD WINAPI RasEnumDevicesW(LPRASDEVINFOW lpRasDevinfo, LPDWORD lpcb, LPDWORD lpcDevices)
{
    if (!lpcb || !lpcDevices)
        return ERROR_INVALID_PARAMETER;

    TRACE("(%p, %p, %p)\n", lpRasDevinfo, lpcb, lpcDevices);

    if (lpRasDevinfo && lpRasDevinfo->dwSize != sizeof(RASDEVINFOW))
        return ERROR_INVALID_SIZE;

    *lpcDevices = 1;

    if (!lpRasDevinfo || (*lpcb < sizeof(RASDEVINFOW)))
    {
        *lpcb = sizeof(RASDEVINFOW);
        return ERROR_BUFFER_TOO_SMALL;
    }
    wcscpy(lpRasDevinfo->szDeviceType, L"modem");
    wcscpy(lpRasDevinfo->szDeviceName, L"WINE virtmodem");
    return ERROR_SUCCESS;
}

/* Country info */

DWORD WINAPI RasGetCountryInfoW(LPRASCTRYINFOW info, LPDWORD lpdwSize)
{
    static const WCHAR us_name[] = L"United States";
    DWORD needed = sizeof(RASCTRYINFOW) + sizeof(us_name);

    TRACE("(%p, %p)\n", info, lpdwSize);
    if (!info || !lpdwSize)
        return ERROR_INVALID_PARAMETER;
    if (info->dwSize != sizeof(RASCTRYINFOW))
        return ERROR_INVALID_SIZE;
    if (*lpdwSize < needed)
    {
        *lpdwSize = needed;
        return ERROR_BUFFER_TOO_SMALL;
    }
    info->dwCountryID = 1;
    info->dwNextCountryID = 0;
    info->dwCountryCode = 1;
    info->dwCountryNameOffset = sizeof(RASCTRYINFOW);
    memcpy((BYTE *)info + sizeof(RASCTRYINFOW), us_name, sizeof(us_name));
    *lpdwSize = needed;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetCountryInfoA(LPRASCTRYINFOA info, LPDWORD lpdwSize)
{
    static const char us_name[] = "United States";
    DWORD needed = sizeof(RASCTRYINFOA) + sizeof(us_name);

    TRACE("(%p, %p)\n", info, lpdwSize);
    if (!info || !lpdwSize)
        return ERROR_INVALID_PARAMETER;
    if (info->dwSize != sizeof(RASCTRYINFOA))
        return ERROR_INVALID_SIZE;
    if (*lpdwSize < needed)
    {
        *lpdwSize = needed;
        return ERROR_BUFFER_TOO_SMALL;
    }
    info->dwCountryID = 1;
    info->dwNextCountryID = 0;
    info->dwCountryCode = 1;
    info->dwCountryNameOffset = sizeof(RASCTRYINFOA);
    memcpy((BYTE *)info + sizeof(RASCTRYINFOA), us_name, sizeof(us_name));
    *lpdwSize = needed;
    return ERROR_SUCCESS;
}

/* Autodial */

DWORD WINAPI RasEnumAutodialAddressesA(LPSTR *addresses, LPDWORD lpcb, LPDWORD count)
{
    TRACE("(%p, %p, %p)\n", addresses, lpcb, count);
    if (!lpcb || !count) return ERROR_INVALID_PARAMETER;
    *lpcb = 0;
    *count = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasEnumAutodialAddressesW(LPWSTR *addresses, LPDWORD lpcb, LPDWORD count)
{
    TRACE("(%p, %p, %p)\n", addresses, lpcb, count);
    if (!lpcb || !count) return ERROR_INVALID_PARAMETER;
    *lpcb = 0;
    *count = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetAutodialAddressA(LPCSTR address, LPDWORD reserved, LPRASAUTODIALENTRYA entries,
                                    LPDWORD lpcb, LPDWORD count)
{
    TRACE("(%s, %p, %p, %p, %p)\n", debugstr_a(address), reserved, entries, lpcb, count);
    if (!address || !lpcb || !count) return ERROR_INVALID_PARAMETER;
    *lpcb = 0;
    *count = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetAutodialAddressW(LPCWSTR address, LPDWORD reserved, LPRASAUTODIALENTRYW entries,
                                    LPDWORD lpcb, LPDWORD count)
{
    TRACE("(%s, %p, %p, %p, %p)\n", debugstr_w(address), reserved, entries, lpcb, count);
    if (!address || !lpcb || !count) return ERROR_INVALID_PARAMETER;
    *lpcb = 0;
    *count = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetAutodialAddressA(LPCSTR address, DWORD reserved, LPRASAUTODIALENTRYA entries,
                                    DWORD cb, DWORD count)
{
    TRACE("(%s, %lu, %p, %lu, %lu)\n", debugstr_a(address), reserved, entries, cb, count);
    if (!address) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetAutodialAddressW(LPCWSTR address, DWORD reserved, LPRASAUTODIALENTRYW entries,
                                    DWORD cb, DWORD count)
{
    TRACE("(%s, %lu, %p, %lu, %lu)\n", debugstr_w(address), reserved, entries, cb, count);
    if (!address) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetAutodialEnableA(DWORD location, LPBOOL enabled)
{
    TRACE("(%lu, %p)\n", location, enabled);
    if (!enabled) return ERROR_INVALID_PARAMETER;
    EnterCriticalSection(&ras_cs);
    *enabled = autodial_enabled;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetAutodialEnableW(DWORD location, LPBOOL enabled)
{
    return RasGetAutodialEnableA(location, enabled);
}

DWORD WINAPI RasSetAutodialEnableA(DWORD location, BOOL enabled)
{
    TRACE("(%lu, %d)\n", location, enabled);
    EnterCriticalSection(&ras_cs);
    autodial_enabled = enabled ? TRUE : FALSE;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetAutodialEnableW(DWORD location, BOOL enabled)
{
    return RasSetAutodialEnableA(location, enabled);
}

DWORD WINAPI RasGetAutodialParamA(DWORD key, LPVOID value, LPDWORD cb_value)
{
    DWORD val = 0;

    TRACE("(%lu, %p, %p)\n", key, value, cb_value);
    if (!cb_value) return ERROR_INVALID_PARAMETER;
    if (!value || *cb_value < sizeof(DWORD))
    {
        *cb_value = sizeof(DWORD);
        return ERROR_BUFFER_TOO_SMALL;
    }
    EnterCriticalSection(&ras_cs);
    if (key == RASADP_FailedConnectionTimeout) val = autodial_timeout;
    else if (key == RASADP_ConnectionQueryTimeout) val = autodial_attempts;
    LeaveCriticalSection(&ras_cs);
    *(DWORD *)value = val;
    *cb_value = sizeof(DWORD);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetAutodialParamW(DWORD key, LPVOID value, LPDWORD cb_value)
{
    return RasGetAutodialParamA(key, value, cb_value);
}

DWORD WINAPI RasSetAutodialParamA(DWORD key, LPVOID value, DWORD cb_value)
{
    TRACE("(%lu, %p, %lu)\n", key, value, cb_value);
    if (!value || cb_value < sizeof(DWORD)) return ERROR_INVALID_PARAMETER;
    EnterCriticalSection(&ras_cs);
    if (key == RASADP_FailedConnectionTimeout) autodial_timeout = *(DWORD *)value;
    else if (key == RASADP_ConnectionQueryTimeout) autodial_attempts = *(DWORD *)value;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetAutodialParamW(DWORD key, LPVOID value, DWORD cb_value)
{
    return RasSetAutodialParamA(key, value, cb_value);
}

DWORD WINAPI RasQuerySharedAutoDial(BOOL *enabled)
{
    if (!enabled) return ERROR_INVALID_PARAMETER;
    EnterCriticalSection(&ras_cs);
    *enabled = shared_autodial;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasSetSharedAutoDial(BOOL enabled)
{
    EnterCriticalSection(&ras_cs);
    shared_autodial = enabled ? TRUE : FALSE;
    LeaveCriticalSection(&ras_cs);
    return ERROR_SUCCESS;
}

/* Error Strings */

static const WCHAR *ras_error_message(UINT err)
{
    switch (err)
    {
    case ERROR_SUCCESS: return L"The operation completed successfully.";
    case ERROR_BUFFER_TOO_SMALL: return L"The buffer is too small.";
    case ERROR_INVALID_SIZE: return L"The structure size is incorrect.";
    case ERROR_CANNOT_FIND_PHONEBOOK_ENTRY: return L"Cannot find the phone book entry.";
    case ERROR_INVALID_NAME: return L"The entry name is invalid.";
    case ERROR_NO_CONNECTION: return L"There is no active remote access connection.";
    case ERROR_PORT_NOT_CONNECTED: return L"The port is not connected.";
    case ERROR_AUTHENTICATION_FAILURE: return L"Remote access authentication failed.";
    case ERROR_USER_DISCONNECTION: return L"The connection was closed by the user.";
    case ERROR_INVALID_PORT_HANDLE: return L"The port handle is invalid.";
    case ERROR_ALREADY_EXISTS: return L"The phone book entry already exists.";
    default: return NULL;
    }
}

DWORD WINAPI RasGetErrorStringW(UINT err, LPWSTR buf, DWORD buf_chars)
{
    const WCHAR *msg;
    WCHAR tmp[96];
    DWORD len;

    TRACE("(0x%x, %p, %lu)\n", err, buf, buf_chars);
    if (!buf || !buf_chars)
        return ERROR_INVALID_PARAMETER;

    msg = ras_error_message(err);
    if (!msg)
    {
        swprintf(tmp, ARRAY_SIZE(tmp), L"Remote Access error %u", err);
        msg = tmp;
    }
    len = (DWORD)wcslen(msg);
    if (len >= buf_chars)
    {
        memcpy(buf, msg, (buf_chars - 1) * sizeof(WCHAR));
        buf[buf_chars - 1] = 0;
        return ERROR_SUCCESS;
    }
    memcpy(buf, msg, (len + 1) * sizeof(WCHAR));
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetErrorStringA(UINT err, LPSTR buf, DWORD buf_chars)
{
    WCHAR tmp[256];
    DWORD ret;

    TRACE("(0x%x, %p, %lu)\n", err, buf, buf_chars);
    if (!buf || !buf_chars)
        return ERROR_INVALID_PARAMETER;

    ret = RasGetErrorStringW(err, tmp, ARRAY_SIZE(tmp));
    if (ret != ERROR_SUCCESS)
        return ret;
    wide_to_ansi(tmp, buf, buf_chars);
    return ERROR_SUCCESS;
}

DWORD WINAPIV RasGetErrorStringEx(UINT err, LPWSTR buf, DWORD buf_chars, ...)
{
    return RasGetErrorStringW(err, buf, buf_chars);
}

DWORD WINAPI RasGetConnectionErrorStringW(HRASCONN conn, LPWSTR *out_str)
{
    if (!out_str) return ERROR_INVALID_PARAMETER;
    *out_str = NULL;
    return ERROR_INVALID_HANDLE;
}

/* Projection / Stats / Connection helpers */

DWORD WINAPI RasGetProjectionInfoA(HRASCONN hrasconn, RASPROJECTION rasprojection, LPVOID lpprojection, LPDWORD lpcb)
{
    TRACE("(%p, 0x%x, %p, %p)\n", hrasconn, rasprojection, lpprojection, lpcb);
    if (!lpcb) return ERROR_INVALID_PARAMETER;
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasGetProjectionInfoW(HRASCONN hrasconn, RASPROJECTION rasprojection, LPVOID lpprojection, LPDWORD lpcb)
{
    TRACE("(%p, 0x%x, %p, %p)\n", hrasconn, rasprojection, lpprojection, lpcb);
    if (!lpcb) return ERROR_INVALID_PARAMETER;
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasGetProjectionInfoEx(HRASCONN hrasconn, void *info, LPDWORD lpcb)
{
    TRACE("(%p, %p, %p)\n", hrasconn, info, lpcb);
    if (!lpcb) return ERROR_INVALID_PARAMETER;
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI RasGetLinkStatistics(HRASCONN connection, DWORD entry, RAS_STATS *statistics)
{
    TRACE("(%p, %lu, %p)\n", connection, entry, statistics);
    if (!statistics) return ERROR_INVALID_PARAMETER;
    memset(statistics, 0, sizeof(*statistics));
    statistics->dwSize = sizeof(*statistics);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasGetConnectionStatistics(HRASCONN connection, RAS_STATS *statistics)
{
    TRACE("(%p, %p)\n", connection, statistics);
    if (!statistics) return ERROR_INVALID_PARAMETER;
    if (!connection) return ERROR_INVALID_HANDLE;
    memset(statistics, 0, sizeof(*statistics));
    statistics->dwSize = sizeof(*statistics);
    return ERROR_SUCCESS;
}

DWORD WINAPI RasClearConnectionStatistics(HRASCONN connection)
{
    TRACE("(%p)\n", connection);
    if (!connection) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasClearLinkStatistics(HRASCONN connection, DWORD subentry)
{
    TRACE("(%p, %lu)\n", connection, subentry);
    if (!connection) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI RasUpdateConnection(HRASCONN connection, void *params)
{
    TRACE("(%p, %p)\n", connection, params);
    if (!connection || !params) return ERROR_INVALID_PARAMETER;
    return ERROR_INVALID_HANDLE;
}

HANDLE WINAPI RasGetHport(HRASCONN connection)
{
    TRACE("(%p)\n", connection);
    return INVALID_HANDLE_VALUE;
}

DWORD WINAPI RasGetEntryHrasconnW(LPCWSTR phonebook, LPCWSTR entry, LPHRASCONN conn)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(phonebook), debugstr_w(entry), conn);
    if (!entry || !conn) return ERROR_INVALID_PARAMETER;
    *conn = NULL;
    return ERROR_NO_CONNECTION;
}
