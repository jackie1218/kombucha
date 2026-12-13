/*
 * Windows Diagnostic Infrastructure (wdi.dll)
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winerror.h"
#include "guiddef.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(wdi);

#define WDI_INSTANCE_MAGIC  0x57444949u /* 'WDII' */
#define WDI_PARAMETER_MAGIC 0x57444950u /* 'WDIP' */

struct wdi_parameter
{
    DWORD magic;
    struct list entry;
    DWORD flags;
    GUID module_id;
    LPWSTR name;
    BYTE *data;
    DWORD data_len;
};

struct wdi_instance
{
    DWORD magic;
    GUID scenario_id;
    GUID instance_id;
    GUID activity_id;
    GUID module_id;
    GUID resolution_id;
    LCID lcid;
    DWORD problem_result;
    DWORD progress_type;
    DWORD feedback;
    DWORD resolution_flags;
    DWORD resolution_priority;
    ULONGLONG resolution_expiration;
    BOOL cancelled;
    struct list params;
    DWORD param_count;
};

static struct wdi_instance *validate_instance(HANDLE handle)
{
    struct wdi_instance *inst = handle;
    if (!inst || inst->magic != WDI_INSTANCE_MAGIC)
        return NULL;
    return inst;
}

static struct wdi_parameter *validate_parameter(HANDLE handle)
{
    struct wdi_parameter *param = handle;
    if (!param || param->magic != WDI_PARAMETER_MAGIC)
        return NULL;
    return param;
}

static LPWSTR wdi_strdup_w(LPCWSTR src)
{
    SIZE_T len;
    LPWSTR dst;

    if (!src)
        return NULL;
    len = (lstrlenW(src) + 1) * sizeof(WCHAR);
    dst = HeapAlloc(GetProcessHeap(), 0, len);
    if (dst)
        memcpy(dst, src, len);
    return dst;
}

static void wdi_free_parameter(struct wdi_parameter *param)
{
    if (!param)
        return;
    param->magic = 0;
    HeapFree(GetProcessHeap(), 0, param->name);
    HeapFree(GetProcessHeap(), 0, param->data);
    HeapFree(GetProcessHeap(), 0, param);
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

void WINAPI ServiceMain(DWORD argc, LPWSTR *argv)
{
    FIXME("(%lu, %p) stub\n", argc, argv);
}

HRESULT WINAPI WdiCreateInstance(const GUID *scenario_id, const GUID *instance_id, HANDLE *out_instance)
{
    struct wdi_instance *inst;

    TRACE("(%s, %s, %p)\n", debugstr_guid(scenario_id), debugstr_guid(instance_id), out_instance);

    if (!scenario_id || !out_instance)
        return E_INVALIDARG;

    *out_instance = NULL;

    inst = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*inst));
    if (!inst)
        return E_OUTOFMEMORY;

    inst->magic = WDI_INSTANCE_MAGIC;
    inst->scenario_id = *scenario_id;
    if (instance_id)
        inst->instance_id = *instance_id;
    inst->lcid = GetUserDefaultLCID();
    list_init(&inst->params);

    *out_instance = inst;
    return S_OK;
}

HRESULT WINAPI WdiOpenInstance(const GUID *instance_id, HANDLE *out_instance)
{
    struct wdi_instance *inst;

    TRACE("(%s, %p)\n", debugstr_guid(instance_id), out_instance);

    if (!instance_id || !out_instance)
        return E_INVALIDARG;

    *out_instance = NULL;

    inst = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*inst));
    if (!inst)
        return E_OUTOFMEMORY;

    inst->magic = WDI_INSTANCE_MAGIC;
    inst->instance_id = *instance_id;
    inst->lcid = GetUserDefaultLCID();
    list_init(&inst->params);

    *out_instance = inst;
    return S_OK;
}

HRESULT WINAPI WdiCloseInstance(HANDLE instance)
{
    struct wdi_instance *inst = validate_instance(instance);
    struct wdi_parameter *param, *next;

    TRACE("(%p)\n", instance);

    if (!inst)
        return E_INVALIDARG;

    LIST_FOR_EACH_ENTRY_SAFE(param, next, &inst->params, struct wdi_parameter, entry)
    {
        list_remove(&param->entry);
        wdi_free_parameter(param);
    }

    inst->magic = 0;
    HeapFree(GetProcessHeap(), 0, inst);
    return S_OK;
}

HRESULT WINAPI WdiAddFileToInstance(HANDLE instance, LPCWSTR file_path)
{
    struct wdi_instance *inst = validate_instance(instance);

    FIXME("(%p, %s) stub\n", instance, debugstr_w(file_path));

    if (!inst || !file_path || !file_path[0])
        return E_INVALIDARG;

    return S_OK;
}

HRESULT WINAPI WdiAddParameter(HANDLE instance, DWORD flags, LPCWSTR name, DWORD data_len, const void *data)
{
    struct wdi_instance *inst = validate_instance(instance);
    struct wdi_parameter *param;

    TRACE("(%p, %#lx, %s, %lu, %p)\n", instance, flags, debugstr_w(name), data_len, data);

    if (!inst || !name || !name[0] || (data_len && !data))
        return E_INVALIDARG;

    param = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*param));
    if (!param)
        return E_OUTOFMEMORY;

    param->magic = WDI_PARAMETER_MAGIC;
    param->flags = flags;
    param->module_id = inst->module_id;
    param->name = wdi_strdup_w(name);
    if (!param->name)
    {
        wdi_free_parameter(param);
        return E_OUTOFMEMORY;
    }

    if (data_len)
    {
        param->data = HeapAlloc(GetProcessHeap(), 0, data_len);
        if (!param->data)
        {
            wdi_free_parameter(param);
            return E_OUTOFMEMORY;
        }
        memcpy(param->data, data, data_len);
        param->data_len = data_len;
    }

    list_add_tail(&inst->params, &param->entry);
    inst->param_count++;
    return S_OK;
}

HRESULT WINAPI WdiCancel(HANDLE instance)
{
    struct wdi_instance *inst = validate_instance(instance);

    TRACE("(%p)\n", instance);

    if (!inst)
        return E_INVALIDARG;

    inst->cancelled = TRUE;
    return S_OK;
}

HRESULT WINAPI WdiDeleteQueuedResolution(const GUID *scenario_id, const GUID *instance_id)
{
    FIXME("(%s, %s) stub\n", debugstr_guid(scenario_id), debugstr_guid(instance_id));
    if (!scenario_id || !instance_id)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiDiagnose(HANDLE instance, PVOID callback, DWORD flags)
{
    struct wdi_instance *inst = validate_instance(instance);

    FIXME("(%p, %p, %#lx) stub\n", instance, callback, flags);

    if (!inst)
        return E_INVALIDARG;

    return S_OK;
}

HRESULT WINAPI WdiGetClientActivityId(HANDLE instance, GUID *activity_id)
{
    struct wdi_instance *inst = validate_instance(instance);

    TRACE("(%p, %p)\n", instance, activity_id);

    if (!inst || !activity_id)
        return E_INVALIDARG;

    *activity_id = inst->activity_id;
    return S_OK;
}

HRESULT WINAPI WdiGetClientLCID(HANDLE instance, LCID *lcid)
{
    struct wdi_instance *inst = validate_instance(instance);

    TRACE("(%p, %p)\n", instance, lcid);

    if (!inst || !lcid)
        return E_INVALIDARG;

    *lcid = inst->lcid;
    return S_OK;
}

HRESULT WINAPI WdiGetDiagnosticModuleId(HANDLE instance, GUID *module_id)
{
    struct wdi_instance *inst = validate_instance(instance);

    TRACE("(%p, %p)\n", instance, module_id);

    if (!inst || !module_id)
        return E_INVALIDARG;

    *module_id = inst->module_id;
    return S_OK;
}

HRESULT WINAPI WdiGetEvent(HANDLE instance, PVOID *event_data, DWORD *event_size)
{
    struct wdi_instance *inst = validate_instance(instance);

    FIXME("(%p, %p, %p) stub\n", instance, event_data, event_size);

    if (!inst || !event_data)
        return E_INVALIDARG;

    *event_data = NULL;
    if (event_size)
        *event_size = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetInstanceFilePath(HANDLE instance, DWORD buf_len, LPWSTR buf)
{
    struct wdi_instance *inst = validate_instance(instance);

    FIXME("(%p, %lu, %p) stub\n", instance, buf_len, buf);

    if (!inst || !buf || !buf_len)
        return E_INVALIDARG;

    buf[0] = 0;
    return S_OK;
}

HRESULT WINAPI WdiGetInstanceId(HANDLE instance, GUID *instance_id)
{
    struct wdi_instance *inst = validate_instance(instance);

    TRACE("(%p, %p)\n", instance, instance_id);

    if (!inst || !instance_id)
        return E_INVALIDARG;

    *instance_id = inst->instance_id;
    return S_OK;
}

HRESULT WINAPI WdiGetLoggerSnapshotPath(HANDLE instance, LPCWSTR logger_name, DWORD buf_len, LPWSTR buf)
{
    struct wdi_instance *inst = validate_instance(instance);

    FIXME("(%p, %s, %lu, %p) stub\n", instance, debugstr_w(logger_name), buf_len, buf);

    if (!inst || !logger_name || !buf || !buf_len)
        return E_INVALIDARG;

    buf[0] = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetParameterByIndex(HANDLE instance, DWORD index, HANDLE *out_param)
{
    struct wdi_instance *inst = validate_instance(instance);
    struct wdi_parameter *param;
    DWORD i = 0;

    TRACE("(%p, %lu, %p)\n", instance, index, out_param);

    if (!inst || !out_param)
        return E_INVALIDARG;

    *out_param = NULL;
    LIST_FOR_EACH_ENTRY(param, &inst->params, struct wdi_parameter, entry)
    {
        if (i == index)
        {
            *out_param = param;
            return S_OK;
        }
        i++;
    }

    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetParameterByName(HANDLE instance, const GUID *module_id, LPCWSTR name, HANDLE *out_param)
{
    struct wdi_instance *inst = validate_instance(instance);
    struct wdi_parameter *param;

    TRACE("(%p, %s, %s, %p)\n", instance, debugstr_guid(module_id), debugstr_w(name), out_param);

    if (!inst || !name || !out_param)
        return E_INVALIDARG;

    *out_param = NULL;
    LIST_FOR_EACH_ENTRY(param, &inst->params, struct wdi_parameter, entry)
    {
        if (!lstrcmpiW(param->name, name))
        {
            *out_param = param;
            return S_OK;
        }
    }

    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetParameterCount(HANDLE instance, DWORD *count)
{
    struct wdi_instance *inst = validate_instance(instance);

    TRACE("(%p, %p)\n", instance, count);

    if (!inst || !count)
        return E_INVALIDARG;

    *count = inst->param_count;
    return S_OK;
}

HRESULT WINAPI WdiGetParameterData(HANDLE param_handle, void *buf, DWORD buf_len)
{
    struct wdi_parameter *param = validate_parameter(param_handle);

    TRACE("(%p, %p, %lu)\n", param_handle, buf, buf_len);

    if (!param || (!buf && buf_len))
        return E_INVALIDARG;

    if (buf_len < param->data_len)
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);

    if (param->data_len && param->data)
        memcpy(buf, param->data, param->data_len);

    return S_OK;
}

HRESULT WINAPI WdiGetParameterDataLength(HANDLE param_handle, DWORD *length)
{
    struct wdi_parameter *param = validate_parameter(param_handle);

    TRACE("(%p, %p)\n", param_handle, length);

    if (!param || !length)
        return E_INVALIDARG;

    *length = param->data_len;
    return S_OK;
}

HRESULT WINAPI WdiGetParameterDiagnosticModuleId(HANDLE param_handle, GUID *module_id)
{
    struct wdi_parameter *param = validate_parameter(param_handle);

    TRACE("(%p, %p)\n", param_handle, module_id);

    if (!param || !module_id)
        return E_INVALIDARG;

    *module_id = param->module_id;
    return S_OK;
}

HRESULT WINAPI WdiGetParameterFlags(HANDLE param_handle, DWORD *flags)
{
    struct wdi_parameter *param = validate_parameter(param_handle);

    TRACE("(%p, %p)\n", param_handle, flags);

    if (!param || !flags)
        return E_INVALIDARG;

    *flags = param->flags;
    return S_OK;
}

HRESULT WINAPI WdiGetParameterName(HANDLE param_handle, LPWSTR buf, DWORD buf_len)
{
    struct wdi_parameter *param = validate_parameter(param_handle);
    DWORD needed;

    TRACE("(%p, %p, %lu)\n", param_handle, buf, buf_len);

    if (!param || !buf || !buf_len)
        return E_INVALIDARG;

    needed = lstrlenW(param->name) + 1;
    if (buf_len < needed)
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);

    memcpy(buf, param->name, needed * sizeof(WCHAR));
    return S_OK;
}

HRESULT WINAPI WdiGetProgress(HANDLE instance, DWORD *progress_type, LPWSTR *status_text,
                              DWORD *percent, PVOID *context)
{
    struct wdi_instance *inst = validate_instance(instance);

    TRACE("(%p, %p, %p, %p, %p)\n", instance, progress_type, status_text, percent, context);

    if (!inst)
        return E_INVALIDARG;

    if (progress_type)
        *progress_type = inst->progress_type;
    if (status_text)
        *status_text = NULL;
    if (percent)
        *percent = 0;
    if (context)
        *context = NULL;
    return S_OK;
}

HRESULT WINAPI WdiGetQueuedResolutionAudience(const GUID *scenario_id, const GUID *instance_id, DWORD *audience)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(scenario_id), debugstr_guid(instance_id), audience);
    if (!scenario_id || !instance_id || !audience)
        return E_INVALIDARG;
    *audience = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetQueuedResolutionExpirationDate(const GUID *scenario_id, const GUID *instance_id, FILETIME *date)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(scenario_id), debugstr_guid(instance_id), date);
    if (!scenario_id || !instance_id || !date)
        return E_INVALIDARG;
    date->dwLowDateTime = 0;
    date->dwHighDateTime = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetQueuedResolutionId(const GUID *scenario_id, const GUID *instance_id, GUID *resolution_id)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(scenario_id), debugstr_guid(instance_id), resolution_id);
    if (!scenario_id || !instance_id || !resolution_id)
        return E_INVALIDARG;
    memset(resolution_id, 0, sizeof(*resolution_id));
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetQueuedResolutionName(const GUID *scenario_id, const GUID *instance_id,
                                          LPWSTR buf, DWORD buf_len)
{
    FIXME("(%s, %s, %p, %lu) stub\n", debugstr_guid(scenario_id), debugstr_guid(instance_id), buf, buf_len);
    if (!scenario_id || !instance_id || !buf || !buf_len)
        return E_INVALIDARG;
    buf[0] = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetQueuedResolutionPriority(const GUID *scenario_id, const GUID *instance_id, DWORD *priority)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(scenario_id), debugstr_guid(instance_id), priority);
    if (!scenario_id || !instance_id || !priority)
        return E_INVALIDARG;
    *priority = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetResult(HANDLE instance, HRESULT *hr_result, DWORD *problem_result, DWORD *resolution_result)
{
    struct wdi_instance *inst = validate_instance(instance);

    TRACE("(%p, %p, %p, %p)\n", instance, hr_result, problem_result, resolution_result);

    if (!inst)
        return E_INVALIDARG;

    if (hr_result)
        *hr_result = S_OK;
    if (problem_result)
        *problem_result = inst->problem_result;
    if (resolution_result)
        *resolution_result = 0;
    return S_OK;
}

HRESULT WINAPI WdiGetScenarioIcon(const GUID *scenario_id, const GUID *instance_id, PVOID *icon)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(scenario_id), debugstr_guid(instance_id), icon);
    if (!scenario_id || !icon)
        return E_INVALIDARG;
    *icon = NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetScenarioInfo(const GUID *scenario_id, PVOID *info, DWORD *count)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_guid(scenario_id), info, count);
    if (!scenario_id || !info)
        return E_INVALIDARG;
    *info = NULL;
    if (count)
        *count = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetScenarioInstanceCreatedDate(const GUID *scenario_id, const GUID *instance_id, FILETIME *date)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(scenario_id), debugstr_guid(instance_id), date);
    if (!scenario_id || !instance_id || !date)
        return E_INVALIDARG;
    date->dwLowDateTime = 0;
    date->dwHighDateTime = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetScenarioInstanceFilePath(const GUID *scenario_id, const GUID *instance_id,
                                              LPWSTR buf, DWORD buf_len)
{
    FIXME("(%s, %s, %p, %lu) stub\n", debugstr_guid(scenario_id), debugstr_guid(instance_id), buf, buf_len);
    if (!scenario_id || !instance_id || !buf || !buf_len)
        return E_INVALIDARG;
    buf[0] = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetScenarioInstanceId(const GUID *scenario_id, DWORD index, GUID *instance_id)
{
    FIXME("(%s, %lu, %p) stub\n", debugstr_guid(scenario_id), index, instance_id);
    if (!scenario_id || !instance_id)
        return E_INVALIDARG;
    memset(instance_id, 0, sizeof(*instance_id));
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetScenarioInstances(const GUID *scenario_id, GUID **instances, DWORD *count)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_guid(scenario_id), instances, count);
    if (!instances || !count)
        return E_INVALIDARG;
    *instances = NULL;
    *count = 0;
    return S_OK;
}

HRESULT WINAPI WdiGetScenarioSourceName(const GUID *scenario_id, const GUID *instance_id,
                                        LPWSTR buf, DWORD buf_len)
{
    FIXME("(%s, %s, %p, %lu) stub\n", debugstr_guid(scenario_id), debugstr_guid(instance_id), buf, buf_len);
    if (!scenario_id || !buf || !buf_len)
        return E_INVALIDARG;
    buf[0] = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiGetScenarioTypeName(const GUID *scenario_id, const GUID *instance_id,
                                      LPWSTR buf, DWORD buf_len)
{
    FIXME("(%s, %s, %p, %lu) stub\n", debugstr_guid(scenario_id), debugstr_guid(instance_id), buf, buf_len);
    if (!scenario_id || !buf || !buf_len)
        return E_INVALIDARG;
    buf[0] = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiImpersonateClient(HANDLE instance)
{
    struct wdi_instance *inst = validate_instance(instance);

    FIXME("(%p) stub\n", instance);

    if (!inst)
        return E_INVALIDARG;

    return S_OK;
}

HRESULT WINAPI WdiIsQueuedResolutionAdmin(const GUID *scenario_id, const GUID *instance_id, BOOL *is_admin)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(scenario_id), debugstr_guid(instance_id), is_admin);
    if (!scenario_id || !instance_id || !is_admin)
        return E_INVALIDARG;
    *is_admin = FALSE;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiLaunchQueuedResolution(const GUID *scenario_id, const GUID *instance_id)
{
    FIXME("(%s, %s) stub\n", debugstr_guid(scenario_id), debugstr_guid(instance_id));
    if (!scenario_id || !instance_id)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WdiQueueCurrentResolution(HANDLE instance, DWORD flags, DWORD priority, PVOID context)
{
    struct wdi_instance *inst = validate_instance(instance);

    FIXME("(%p, %#lx, %lu, %p) stub\n", instance, flags, priority, context);

    if (!inst)
        return E_INVALIDARG;

    return S_OK;
}

HRESULT WINAPI WdiResolve(HANDLE instance, PVOID callback)
{
    struct wdi_instance *inst = validate_instance(instance);

    FIXME("(%p, %p) stub\n", instance, callback);

    if (!inst)
        return E_INVALIDARG;

    return S_OK;
}

BOOL WINAPI WdiRevertToSelf(void)
{
    TRACE("()\n");
    return RevertToSelf();
}

HRESULT WINAPI WdiSetFeedback(HANDLE instance, DWORD feedback)
{
    struct wdi_instance *inst = validate_instance(instance);

    TRACE("(%p, %#lx)\n", instance, feedback);

    if (!inst)
        return E_INVALIDARG;

    inst->feedback = feedback;
    return S_OK;
}

HRESULT WINAPI WdiSetProblemDetectionResult(HANDLE instance, DWORD result)
{
    struct wdi_instance *inst = validate_instance(instance);

    TRACE("(%p, %#lx)\n", instance, result);

    if (!inst)
        return E_INVALIDARG;

    inst->problem_result = result;
    return S_OK;
}

HRESULT WINAPI WdiSetProgress(HANDLE instance, PVOID context, DWORD progress_type, LPCWSTR status_text)
{
    struct wdi_instance *inst = validate_instance(instance);

    TRACE("(%p, %p, %#lx, %s)\n", instance, context, progress_type, debugstr_w(status_text));

    if (!inst)
        return E_INVALIDARG;

    inst->progress_type = progress_type;
    return S_OK;
}

HRESULT WINAPI WdiSetResolution(HANDLE instance, const GUID *resolution_id, PVOID context,
                                DWORD priority, DWORD flags, ULONGLONG expiration)
{
    struct wdi_instance *inst = validate_instance(instance);

    TRACE("(%p, %s, %p, %lu, %#lx, %#I64x)\n",
          instance, debugstr_guid(resolution_id), context, priority, flags, expiration);

    if (!inst || !resolution_id)
        return E_INVALIDARG;

    inst->resolution_id = *resolution_id;
    inst->resolution_priority = priority;
    inst->resolution_flags = flags;
    inst->resolution_expiration = expiration;
    return S_OK;
}

HRESULT WINAPI WdipLaunchLocalHost(PVOID context)
{
    FIXME("(%p) stub\n", context);
    return E_NOTIMPL;
}

void WINAPI WdipLaunchRunDLLUserHost(void)
{
    FIXME("() stub\n");
}
