/*
 * Copyright 2022 Jacek Caban for CodeWeavers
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

#include <stdint.h>
#include <windows.h>
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(vulkan);

#define VK_SUCCESS 0
#define VK_ERROR_EXTENSION_NOT_PRESENT (-7)

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    if (reason != DLL_PROCESS_ATTACH) return TRUE;

    DisableThreadLibraryCalls(hinst);
    GetDpiForSystem(); /* make sure that user32 is loaded */
    return TRUE;
}

int32_t WINAPI vkCreateDisplayModeKHR(void *physical_device, uint64_t display,
        const void *create_info, const void *allocator, uint64_t *mode)
{
    FIXME("(%p, %#I64x, %p, %p, %p) stub\n", physical_device, display, create_info, allocator, mode);
    return VK_ERROR_EXTENSION_NOT_PRESENT;
}

int32_t WINAPI vkCreateDisplayPlaneSurfaceKHR(void *instance, const void *create_info,
        const void *allocator, uint64_t *surface)
{
    FIXME("(%p, %p, %p, %p) stub\n", instance, create_info, allocator, surface);
    return VK_ERROR_EXTENSION_NOT_PRESENT;
}

int32_t WINAPI vkCreateHeadlessSurfaceEXT(void *instance, const void *create_info,
        const void *allocator, uint64_t *surface)
{
    FIXME("(%p, %p, %p, %p) stub\n", instance, create_info, allocator, surface);
    return VK_ERROR_EXTENSION_NOT_PRESENT;
}

int32_t WINAPI vkCreateSharedSwapchainsKHR(void *device, uint32_t swapchain_count,
        const void *create_infos, const void *allocator, uint64_t *swapchains)
{
    FIXME("(%p, %u, %p, %p, %p) stub\n", device, swapchain_count, create_infos, allocator, swapchains);
    return VK_ERROR_EXTENSION_NOT_PRESENT;
}

int32_t WINAPI vkGetDisplayModeProperties2KHR(void *physical_device, uint64_t display,
        uint32_t *property_count, void *properties)
{
    FIXME("(%p, %#I64x, %p, %p) stub\n", physical_device, display, property_count, properties);
    if (property_count) *property_count = 0;
    return VK_SUCCESS;
}

int32_t WINAPI vkGetDisplayModePropertiesKHR(void *physical_device, uint64_t display,
        uint32_t *property_count, void *properties)
{
    FIXME("(%p, %#I64x, %p, %p) stub\n", physical_device, display, property_count, properties);
    if (property_count) *property_count = 0;
    return VK_SUCCESS;
}

int32_t WINAPI vkGetDisplayPlaneCapabilities2KHR(void *physical_device, const void *display_plane_info,
        void *capabilities)
{
    FIXME("(%p, %p, %p) stub\n", physical_device, display_plane_info, capabilities);
    return VK_ERROR_EXTENSION_NOT_PRESENT;
}

int32_t WINAPI vkGetDisplayPlaneCapabilitiesKHR(void *physical_device, uint64_t mode,
        uint32_t plane_index, void *capabilities)
{
    FIXME("(%p, %#I64x, %u, %p) stub\n", physical_device, mode, plane_index, capabilities);
    return VK_ERROR_EXTENSION_NOT_PRESENT;
}

int32_t WINAPI vkGetDisplayPlaneSupportedDisplaysKHR(void *physical_device, uint32_t plane_index,
        uint32_t *display_count, uint64_t *displays)
{
    FIXME("(%p, %u, %p, %p) stub\n", physical_device, plane_index, display_count, displays);
    if (display_count) *display_count = 0;
    return VK_SUCCESS;
}

int32_t WINAPI vkGetPhysicalDeviceDisplayPlaneProperties2KHR(void *physical_device,
        uint32_t *property_count, void *properties)
{
    FIXME("(%p, %p, %p) stub\n", physical_device, property_count, properties);
    if (property_count) *property_count = 0;
    return VK_SUCCESS;
}

int32_t WINAPI vkGetPhysicalDeviceDisplayPlanePropertiesKHR(void *physical_device,
        uint32_t *property_count, void *properties)
{
    FIXME("(%p, %p, %p) stub\n", physical_device, property_count, properties);
    if (property_count) *property_count = 0;
    return VK_SUCCESS;
}

int32_t WINAPI vkGetPhysicalDeviceDisplayProperties2KHR(void *physical_device,
        uint32_t *property_count, void *properties)
{
    FIXME("(%p, %p, %p) stub\n", physical_device, property_count, properties);
    if (property_count) *property_count = 0;
    return VK_SUCCESS;
}

int32_t WINAPI vkGetPhysicalDeviceDisplayPropertiesKHR(void *physical_device,
        uint32_t *property_count, void *properties)
{
    FIXME("(%p, %p, %p) stub\n", physical_device, property_count, properties);
    if (property_count) *property_count = 0;
    return VK_SUCCESS;
}
