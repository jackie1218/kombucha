/*
 * Media Foundation Sensor Group & Virtual Camera (mfsensorgroup.dll)
 *
 * Copyright 2026 Kombucha Contributors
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
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mfsensorgroup);

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_FALSE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv)
        return E_INVALIDARG;
    *ppv = NULL;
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

HRESULT WINAPI MFCheckProcessCapabilities(DWORD pid, void *p2, void *p3, BOOL *result)
{
    FIXME("(%lu, %p, %p, %p) stub\n", pid, p2, p3, result);
    if (!result)
        return E_POINTER;
    *result = FALSE;
    return S_OK;
}

HRESULT WINAPI MFCleanupVirtualCameraEntries(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI MFCloneSensorProfile(void *src, void **dest)
{
    FIXME("(%p, %p) stub\n", src, dest);
    if (!src || !dest)
        return E_POINTER;
    *dest = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateCameraControlMonitor(LPCWSTR symbolic_link, void *callback, void **monitor)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(symbolic_link), callback, monitor);
    if (!monitor)
        return E_POINTER;
    *monitor = NULL;
    if (!symbolic_link || !callback)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateCameraOcclusionStateMonitor(LPCWSTR symbolic_link, void *callback, void **monitor)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(symbolic_link), callback, monitor);
    if (!monitor)
        return E_POINTER;
    *monitor = NULL;
    if (!symbolic_link || !callback)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateConfigurationEntry(LPCWSTR name, DWORD flags, void *attrs, void **entry)
{
    FIXME("(%s, %#lx, %p, %p) stub\n", debugstr_w(name), flags, attrs, entry);
    if (!entry)
        return E_POINTER;
    *entry = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreatePackageFamilyNameTag(LPCWSTR family_name, DWORD flags, void *p3, void **tag)
{
    FIXME("(%s, %#lx, %p, %p) stub\n", debugstr_w(family_name), flags, p3, tag);
    if (!tag)
        return E_POINTER;
    *tag = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreatePassthroughTranslatedMediaType(void *src_type, void *attrs, void **out_type)
{
    FIXME("(%p, %p, %p) stub\n", src_type, attrs, out_type);
    if (!out_type)
        return E_POINTER;
    *out_type = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateRelativePanelWatcher(LPCWSTR device_id, void *callback, void **watcher)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(device_id), callback, watcher);
    if (!watcher)
        return E_POINTER;
    *watcher = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSensorActivityMonitor(void *callback, void **monitor)
{
    FIXME("(%p, %p) stub\n", callback, monitor);
    if (!monitor)
        return E_POINTER;
    *monitor = NULL;
    if (!callback)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSensorDeviceBlobByObject(void *p1, void *p2, DWORD p3, void *p4, DWORD p5, void *p6, void **blob)
{
    FIXME("(%p, %p, %#lx, %p, %#lx, %p, %p) stub\n", p1, p2, p3, p4, p5, p6, blob);
    if (!blob)
        return E_POINTER;
    *blob = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSensorGroup(LPCWSTR symbolic_link, void **sensor_group)
{
    FIXME("(%s, %p) stub\n", debugstr_w(symbolic_link), sensor_group);
    if (!sensor_group)
        return E_POINTER;
    *sensor_group = NULL;
    if (!symbolic_link)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSensorGroupById(const GUID *id, DWORD flags, void **sensor_group)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_guid(id), flags, sensor_group);
    if (!sensor_group)
        return E_POINTER;
    *sensor_group = NULL;
    if (!id)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSensorGroupCollection(void *attrs, void **collection)
{
    FIXME("(%p, %p) stub\n", attrs, collection);
    if (!collection)
        return E_POINTER;
    *collection = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSensorGroupIdManager(void **manager)
{
    FIXME("(%p) stub\n", manager);
    if (!manager)
        return E_POINTER;
    *manager = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSensorGroupWithOptions(LPCWSTR symbolic_link, DWORD options, void *attrs, void **sensor_group)
{
    FIXME("(%s, %#lx, %p, %p) stub\n", debugstr_w(symbolic_link), options, attrs, sensor_group);
    if (!sensor_group)
        return E_POINTER;
    *sensor_group = NULL;
    if (!symbolic_link)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSensorProfile(const GUID *profile_type, UINT32 index, LPCWSTR constraints, void **profile)
{
    FIXME("(%s, %u, %s, %p) stub\n", debugstr_guid(profile_type), index, debugstr_w(constraints), profile);
    if (!profile)
        return E_POINTER;
    *profile = NULL;
    if (!profile_type)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSensorProfileCollection(void **collection)
{
    FIXME("(%p) stub\n", collection);
    if (!collection)
        return E_POINTER;
    *collection = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSensorProfileWithFlags(const GUID *profile_type, DWORD flags, void **profile)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_guid(profile_type), flags, profile);
    if (!profile)
        return E_POINTER;
    *profile = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateSensorStream(DWORD stream_id, void *attrs, void *media_types, void **stream)
{
    FIXME("(%lu, %p, %p, %p) stub\n", stream_id, attrs, media_types, stream);
    if (!stream)
        return E_POINTER;
    *stream = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateTranslatedMediaType(void *src_type, void *p2, void *p3, void **out_type)
{
    FIXME("(%p, %p, %p, %p) stub\n", src_type, p2, p3, out_type);
    if (!out_type)
        return E_POINTER;
    *out_type = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateTranslatedMediaType2(void *src_type, void *p2, DWORD p3, void *p4, void **out_type)
{
    FIXME("(%p, %p, %#lx, %p, %p) stub\n", src_type, p2, p3, p4, out_type);
    if (!out_type)
        return E_POINTER;
    *out_type = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateTranslatedMediaType3(void *src_type, void *p2, DWORD p3, void *p4, DWORD p5, void **out_type)
{
    FIXME("(%p, %p, %#lx, %p, %#lx, %p) stub\n", src_type, p2, p3, p4, p5, out_type);
    if (!out_type)
        return E_POINTER;
    *out_type = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateVirtualCamera(DWORD type, DWORD lifetime, DWORD access, LPCWSTR friendly_name,
                                     LPCWSTR source_id, const GUID *categories, ULONG category_count,
                                     void **virtual_camera)
{
    FIXME("(%lu, %lu, %lu, %s, %s, %p, %lu, %p) stub\n", type, lifetime, access,
          debugstr_w(friendly_name), debugstr_w(source_id), categories, category_count, virtual_camera);
    if (!virtual_camera)
        return E_POINTER;
    *virtual_camera = NULL;
    if (!friendly_name || !source_id)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFDeleteSensorGroupById(LPCWSTR group_id)
{
    FIXME("(%s) stub\n", debugstr_w(group_id));
    if (!group_id)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFGenerateAndPublishCameraTelemetry(void *info)
{
    FIXME("(%p) stub\n", info);
    return S_OK;
}

HRESULT WINAPI MFGetCameraKLibInformation(void *p1, void *p2, void *p3, void *p4,
                                          void *p5, void *p6, void *p7, void *p8)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, p6, p7, p8);
    return E_NOTIMPL;
}

HRESULT WINAPI MFGetDeviceFromFSUniqueId(LPCWSTR unique_id, DWORD flags, void *p3, void *p4, void **out)
{
    FIXME("(%s, %#lx, %p, %p, %p) stub\n", debugstr_w(unique_id), flags, p3, p4, out);
    if (!out)
        return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFGetDeviceFromSGHash(LPCWSTR hash, DWORD flags, void *p3, void *p4, void **out)
{
    FIXME("(%s, %#lx, %p, %p, %p) stub\n", debugstr_w(hash), flags, p3, p4, out);
    if (!out)
        return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFGetSGCH(void *p1, void *p2, void *p3, void *p4, void *p5, void *p6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, p6);
    if (!p1)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFGetSensorDeviceProperty(LPCWSTR device_id, const void *prop_key, void *prop_type,
                                         void *buf, DWORD buf_size, DWORD *req_size)
{
    FIXME("(%s, %p, %p, %p, %lu, %p) stub\n", debugstr_w(device_id), prop_key, prop_type, buf, buf_size, req_size);
    if (!device_id || !prop_key)
        return E_INVALIDARG;
    if (req_size)
        *req_size = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI MFGetSensorDeviceRegistryProperty(LPCWSTR device_id, LPCWSTR value_name, void *prop_type,
                                                 void *buf, DWORD buf_size, DWORD *req_size)
{
    FIXME("(%s, %s, %p, %p, %lu, %p) stub\n", debugstr_w(device_id), debugstr_w(value_name),
          prop_type, buf, buf_size, req_size);
    if (!device_id || !value_name)
        return E_INVALIDARG;
    if (req_size)
        *req_size = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI MFGetSensorGroupAttributesFromId(LPCWSTR group_id, void **attrs)
{
    FIXME("(%s, %p) stub\n", debugstr_w(group_id), attrs);
    if (!attrs)
        return E_POINTER;
    *attrs = NULL;
    if (!group_id)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFGetSensorGroupIdFromDeviceName(LPCWSTR device_name, LPWSTR buf, DWORD buf_len, DWORD *req_len)
{
    FIXME("(%s, %p, %lu, %p) stub\n", debugstr_w(device_name), buf, buf_len, req_len);
    if (!device_name)
        return E_INVALIDARG;
    if (req_len)
        *req_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI MFGetSensorGroupPropertyName(const void *prop_key, LPWSTR buf, DWORD buf_len, DWORD *req_len)
{
    FIXME("(%p, %p, %lu, %p) stub\n", prop_key, buf, buf_len, req_len);
    if (!prop_key)
        return E_INVALIDARG;
    if (req_len)
        *req_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI MFGetSensorOrientation(LPCWSTR device_id, DWORD *orientation)
{
    FIXME("(%s, %p) stub\n", debugstr_w(device_id), orientation);
    if (!orientation)
        return E_POINTER;
    *orientation = 0;
    if (!device_id)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI MFInitializeSensorGroupStore(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI MFIsCameraDShowBridged(LPCWSTR device_id, BOOL *bridged)
{
    FIXME("(%s, %p) stub\n", debugstr_w(device_id), bridged);
    if (!device_id || !bridged)
        return E_INVALIDARG;
    *bridged = FALSE;
    return S_OK;
}

HRESULT WINAPI MFIsSensorGroupName(LPCWSTR name, BOOL *is_sensor_group)
{
    FIXME("(%s, %p) stub\n", debugstr_w(name), is_sensor_group);
    if (!is_sensor_group)
        return E_POINTER;
    if (!name)
        return E_INVALIDARG;
    *is_sensor_group = FALSE;
    return S_OK;
}

HRESULT WINAPI MFIsStreamAvailableToAppPackage(LPCWSTR symbolic_link, LPCWSTR package_name, BOOL *available)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(symbolic_link), debugstr_w(package_name), available);
    if (!available)
        return E_POINTER;
    if (!symbolic_link)
        return E_INVALIDARG;
    *available = FALSE;
    return S_OK;
}

HRESULT WINAPI MFIsVirtualCameraTypeSupported(DWORD type, BOOL *supported)
{
    FIXME("(%lu, %p) stub\n", type, supported);
    if (!supported)
        return E_POINTER;
    *supported = FALSE;
    return S_OK;
}

HRESULT WINAPI MFIsWindowsStudioEffectAvailable(LPCWSTR device_id, BOOL *available)
{
    FIXME("(%s, %p) stub\n", debugstr_w(device_id), available);
    if (!available)
        return E_POINTER;
    *available = FALSE;
    return S_OK;
}

HRESULT WINAPI MFLoadSensorGroupFromRegistry(LPCWSTR group_id, void **sensor_group)
{
    FIXME("(%s, %p) stub\n", debugstr_w(group_id), sensor_group);
    if (!sensor_group)
        return E_POINTER;
    *sensor_group = NULL;
    if (!group_id)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFLoadSensorProfiles(LPCWSTR device_id, void **collection)
{
    FIXME("(%s, %p) stub\n", debugstr_w(device_id), collection);
    if (!collection)
        return E_POINTER;
    *collection = NULL;
    if (!device_id)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFPublishSensorProfiles(LPCWSTR device_id, void *collection)
{
    FIXME("(%s, %p) stub\n", debugstr_w(device_id), collection);
    if (!device_id || !collection)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFSensorProfileParseFilterSetString(LPCWSTR filter_str, void *p2, void *p3, void *p4)
{
    FIXME("(%s, %p, %p, %p) stub\n", debugstr_w(filter_str), p2, p3, p4);
    if (!filter_str)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MFValidateSensorProfile(void *profile, BOOL *valid)
{
    FIXME("(%p, %p) stub\n", profile, valid);
    if (!valid)
        return E_POINTER;
    *valid = FALSE;
    if (!profile)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI MFWriteSensorGroupDataToRegistry(LPCWSTR group_id, void *p2, void *p3, DWORD p4, void *p5, void *p6)
{
    FIXME("(%s, %p, %p, %#lx, %p, %p) stub\n", debugstr_w(group_id), p2, p3, p4, p5, p6);
    if (!group_id)
        return E_INVALIDARG;
    return E_NOTIMPL;
}
