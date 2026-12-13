/*
 * Diagnostic Data Settings API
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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(diagdata);

#define TELEMETRY_LEVEL_SECURITY  0
#define TELEMETRY_LEVEL_BASIC     1
#define TELEMETRY_LEVEL_ENHANCED  2
#define TELEMETRY_LEVEL_FULL      3

#define TELEMETRY_AUTHORITY_LOCAL 2

static LONG local_telemetry_level = TELEMETRY_LEVEL_BASIC;

const WCHAR * WINAPI TelGetLocalAllowTelemetryRegPath(void)
{
    TRACE("()\n");
    return L"Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\DataCollection";
}

HRESULT WINAPI TelEvaluateActiveSettingAuthority(DWORD *level, DWORD *authority)
{
    TRACE("(%p, %p)\n", level, authority);

    if (!level)
        return E_INVALIDARG;

    *level = (DWORD)InterlockedCompareExchange(&local_telemetry_level, 0, 0);
    if (authority)
        *authority = TELEMETRY_AUTHORITY_LOCAL;
    return S_OK;
}

HRESULT WINAPI TelGetMaximumAllowedTelemetryLevel(DWORD *level)
{
    DWORD authority = 0;

    TRACE("(%p)\n", level);

    if (!level)
        return E_INVALIDARG;

    return TelEvaluateActiveSettingAuthority(level, &authority);
}

HRESULT WINAPI TelGetAllAllowedTelemetryTypes(DWORD *types)
{
    DWORD level = TELEMETRY_LEVEL_SECURITY;
    DWORD authority = 0;
    HRESULT hr;

    TRACE("(%p)\n", types);

    if (!types)
        return E_INVALIDARG;

    *types = 0;
    hr = TelEvaluateActiveSettingAuthority(&level, &authority);
    if (FAILED(hr))
        return hr;

    if (level == TELEMETRY_LEVEL_BASIC)
        *types = 0x1;
    else if (level > TELEMETRY_LEVEL_BASIC)
        *types = 0x7;

    return S_OK;
}

HRESULT WINAPI TelIsTelemetryTypeAllowed(DWORD type)
{
    DWORD allowed = 0;
    HRESULT hr;

    TRACE("(%#lx)\n", type);

    hr = TelGetAllAllowedTelemetryTypes(&allowed);
    if (FAILED(hr))
        return hr;

    return ((allowed & type) == type) ? S_OK : S_FALSE;
}

HRESULT WINAPI TelIsTelemetryTypeAllowedWinRE(DWORD type)
{
    TRACE("(%#lx)\n", type);
    return TelIsTelemetryTypeAllowed(type);
}

HRESULT WINAPI TelGetNumericPolicy(const WCHAR *policy_name, BOOL *is_set, DWORD *value)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(policy_name), is_set, value);

    if (!policy_name || !is_set || !value)
        return E_INVALIDARG;

    *is_set = FALSE;
    *value = 0;
    return S_OK;
}

HRESULT WINAPI TelGetStringPolicy(const WCHAR *policy_name, WCHAR *buffer, DWORD cch)
{
    TRACE("(%s, %p, %lu)\n", debugstr_w(policy_name), buffer, cch);

    if (!policy_name || !buffer)
        return E_INVALIDARG;

    if (cch)
        buffer[0] = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI TelGetRegionalSettingsValue(const WCHAR *setting_name, void *reserved, DWORD *value)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(setting_name), reserved, value);

    if (!setting_name || !value)
        return E_INVALIDARG;

    *value = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

DWORD WINAPI TelGetWerTelemetryMode(void)
{
    DWORD level = TELEMETRY_LEVEL_SECURITY;
    DWORD authority = 0;

    TRACE("()\n");

    if (FAILED(TelEvaluateActiveSettingAuthority(&level, &authority)))
        return TELEMETRY_LEVEL_BASIC;

    if (level == TELEMETRY_LEVEL_SECURITY)
        return 0;
    if (level == TELEMETRY_LEVEL_BASIC)
        return 1;
    return 3;
}

DWORD WINAPI TelGetWerTelemetryModeWinRE(void)
{
    TRACE("()\n");
    return TelGetWerTelemetryMode();
}

BOOL WINAPI TelIsProcessorModeAllowed(void)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI TelIsOsInProcessorMode(BOOL *in_processor_mode)
{
    TRACE("(%p)\n", in_processor_mode);

    if (!in_processor_mode)
        return E_INVALIDARG;

    *in_processor_mode = FALSE;
    return S_OK;
}

BOOL WINAPI TelIsRestrictivePolicySet(const WCHAR *policy_name)
{
    BOOL is_set = FALSE;
    DWORD value = 0;
    HRESULT hr;

    TRACE("(%s)\n", debugstr_w(policy_name));

    hr = TelGetNumericPolicy(policy_name, &is_set, &value);
    if (FAILED(hr))
        return TRUE;

    return is_set && value != 0;
}

HRESULT WINAPI TelSetLocalTelemetrySetting(DWORD level, void *reserved)
{
    DWORD normalized;

    FIXME("(%lu, %p) stub\n", level, reserved);

    normalized = (level == TELEMETRY_LEVEL_ENHANCED) ? TELEMETRY_LEVEL_BASIC : level;
    InterlockedExchange(&local_telemetry_level, (LONG)normalized);
    return S_OK;
}
