/*
 * Windows Store License Manager Client API (LicenseManagerApi.dll)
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

WINE_DEFAULT_DEBUG_CHANNEL(licensemgrapi);

/* Clipc.dll imports */
HRESULT WINAPI ClipCleanUpState(void);
HRESULT WINAPI ClipGetIsAppLicensed(LPCWSTR pfn, void *arg2, void *arg3, void *arg4,
        void *arg5, BOOL *is_licensed, void *arg7);

HRESULT WINAPI Reset(void)
{
    TRACE("()\n");
    return ClipCleanUpState();
}

HRESULT WINAPI BeginAcquireStoreLicenseForPackageActivation(LPCWSTR package_family_name,
        void *arg2, void *arg3)
{
    BOOL licensed = FALSE;

    TRACE("(%s, %p, %p)\n", debugstr_w(package_family_name), arg2, arg3);
    if (!package_family_name || !package_family_name[0])
        return E_INVALIDARG;

    ClipGetIsAppLicensed(package_family_name, NULL, NULL, NULL, NULL, &licensed, NULL);
    TRACE("package %s licensed=%d\n", debugstr_w(package_family_name), licensed);
    return S_OK;
}

HRESULT WINAPI BeginAcquireStoreLicenseForPackageActivation2(LPCWSTR package_family_name,
        DWORD flags, void *arg3, void *arg4)
{
    BOOL licensed = FALSE;

    TRACE("(%s, %#lx, %p, %p)\n", debugstr_w(package_family_name), flags, arg3, arg4);
    if (!package_family_name || !package_family_name[0])
        return E_INVALIDARG;

    ClipGetIsAppLicensed(package_family_name, NULL, NULL, NULL, NULL, &licensed, NULL);
    TRACE("package %s licensed=%d\n", debugstr_w(package_family_name), licensed);
    return S_OK;
}

HRESULT WINAPI EnsureStoreLicenseForOptionalPackageUsage(LPCWSTR main_package_family_name,
        LPCWSTR optional_package_family_name, void *arg3)
{
    BOOL licensed = FALSE;

    TRACE("(%s, %s, %p)\n", debugstr_w(main_package_family_name),
            debugstr_w(optional_package_family_name), arg3);
    if (!main_package_family_name || !optional_package_family_name)
        return E_INVALIDARG;

    ClipGetIsAppLicensed(optional_package_family_name, NULL, NULL, NULL, NULL, &licensed, NULL);
    TRACE("optional package %s licensed=%d\n", debugstr_w(optional_package_family_name), licensed);
    return S_OK;
}

HRESULT WINAPI EnsureStoreLicenseForPackageActivation(LPCWSTR package_family_name, void *arg2)
{
    BOOL licensed = FALSE;

    TRACE("(%s, %p)\n", debugstr_w(package_family_name), arg2);
    if (!package_family_name || !package_family_name[0])
        return E_INVALIDARG;

    ClipGetIsAppLicensed(package_family_name, NULL, NULL, NULL, NULL, &licensed, NULL);
    TRACE("package %s licensed=%d\n", debugstr_w(package_family_name), licensed);
    return S_OK;
}

HRESULT WINAPI EnsureStoreLicenseForPackageActivation2(LPCWSTR package_family_name,
        DWORD flags, void *arg3)
{
    BOOL licensed = FALSE;

    TRACE("(%s, %#lx, %p)\n", debugstr_w(package_family_name), flags, arg3);
    if (!package_family_name || !package_family_name[0])
        return E_INVALIDARG;

    ClipGetIsAppLicensed(package_family_name, NULL, NULL, NULL, NULL, &licensed, NULL);
    TRACE("package %s licensed=%d\n", debugstr_w(package_family_name), licensed);
    return S_OK;
}

HRESULT WINAPI OptionalPackageRundownNotificationForStoreLicense(LPCWSTR main_package_family_name,
        LPCWSTR optional_package_family_name)
{
    TRACE("(%s, %s)\n", debugstr_w(main_package_family_name),
            debugstr_w(optional_package_family_name));
    if (!main_package_family_name || !optional_package_family_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI PackageRundownNotificationForStoreLicense(LPCWSTR package_family_name)
{
    TRACE("(%s)\n", debugstr_w(package_family_name));
    if (!package_family_name || !package_family_name[0])
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI PackageRundownNotificationForStoreLicense2(LPCWSTR package_family_name, DWORD flags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(package_family_name), flags);
    if (!package_family_name || !package_family_name[0])
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI PackageSuspendedNotificationForStoreLicense(LPCWSTR package_family_name)
{
    TRACE("(%s)\n", debugstr_w(package_family_name));
    if (!package_family_name || !package_family_name[0])
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI PackageSuspendedNotificationForStoreLicense2(LPCWSTR package_family_name, DWORD flags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(package_family_name), flags);
    if (!package_family_name || !package_family_name[0])
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI PrecacheStoreLicenseForPackageResume(LPCWSTR package_family_name)
{
    TRACE("(%s)\n", debugstr_w(package_family_name));
    if (!package_family_name || !package_family_name[0])
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI PrecacheStoreLicenseForPackageResume2(LPCWSTR package_family_name, DWORD flags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(package_family_name), flags);
    if (!package_family_name || !package_family_name[0])
        return E_INVALIDARG;
    return S_OK;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}
