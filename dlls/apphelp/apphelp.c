/*
 * Application Compatibility (apphelp.dll) high-level & Shim Engine APIs
 *
 * Copyright 2011 André Hentschel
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

#include <stdlib.h>
#include <string.h>
#include "apphelp_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(apphelp);

static DWORD g_shim_debug_level = 0;

/* Apphelp* APIs */
BOOL WINAPI ApphelpCheckShellObject(REFCLSID clsid, BOOL shim, ULONGLONG *flags)
{
    TRACE("(%s, %d, %p)\n", debugstr_guid(clsid), shim, flags);
    if (flags)
        *flags = 0;
    return TRUE;
}

BOOL WINAPI ApphelpCheckInstallShieldPackage(void *ptr, LPCWSTR path)
{
    TRACE("(%p, %s)\n", ptr, debugstr_w(path));
    return TRUE;
}

BOOL WINAPI ApphelpCheckMsiPackage(GUID *db_guid, GUID *id_guid, DWORD flags, BOOL no_ui)
{
    TRACE("(%s, %s, %#lx, %d)\n", debugstr_guid(db_guid), debugstr_guid(id_guid), flags, no_ui);
    return TRUE;
}

BOOL WINAPI ApphelpCheckExe(LPCWSTR path, BOOL menu_flag, BOOL quiet, BOOL is_exe)
{
    TRACE("(%s, %d, %d, %d)\n", debugstr_w(path), menu_flag, quiet, is_exe);
    return TRUE;
}

BOOL WINAPI ApphelpCheckAPO(const GUID *clsid, LPCWSTR path, DWORD *flags)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(clsid), debugstr_w(path), flags);
    if (flags)
        *flags = 0;
    return TRUE;
}

BOOL WINAPI ApphelpCheckIME(LPCWSTR path)
{
    TRACE("(%s)\n", debugstr_w(path));
    return TRUE;
}

BOOL WINAPI ApphelpCheckModule(LPCWSTR module_path, LPCWSTR exe_path, HANDLE hfile,
                               DWORD flags, DWORD *reason, PVOID *data, DWORD *data_size)
{
    TRACE("(%s, %s, %p, %#lx, %p, %p, %p)\n", debugstr_w(module_path), debugstr_w(exe_path),
          hfile, flags, reason, data, data_size);
    if (reason) *reason = 0;
    if (data) *data = NULL;
    if (data_size) *data_size = 0;
    return TRUE;
}

BOOL WINAPI ApphelpCheckRunAppEx(HANDLE hfile, PVOID unparsed_env, PVOID env,
                                 LPCWSTR exe_path, PVOID reason, DWORD flags,
                                 PVOID *appcompat_data, DWORD *appcompat_size,
                                 PVOID *sxs_data, DWORD *sxs_size,
                                 DWORD *fusion_flags, ULONGLONG *layer_flags,
                                 DWORD *process_flags, DWORD *runtime_platform,
                                 DWORD *unused)
{
    TRACE("(%p, %s, %#lx)\n", hfile, debugstr_w(exe_path), flags);
    if (appcompat_data) *appcompat_data = NULL;
    if (appcompat_size) *appcompat_size = 0;
    if (sxs_data) *sxs_data = NULL;
    if (sxs_size) *sxs_size = 0;
    if (fusion_flags) *fusion_flags = 0;
    if (layer_flags) *layer_flags = 0;
    if (process_flags) *process_flags = 0;
    if (runtime_platform) *runtime_platform = 0;
    return TRUE;
}

BOOL WINAPI ApphelpCheckRunApp(HANDLE hfile, PVOID unparsed_env, PVOID env,
                               LPCWSTR exe_path, PVOID reason, DWORD flags,
                               PVOID *appcompat_data, DWORD *appcompat_size,
                               PVOID *sxs_data, DWORD *sxs_size,
                               DWORD *fusion_flags, ULONGLONG *layer_flags)
{
    return ApphelpCheckRunAppEx(hfile, unparsed_env, env, exe_path, reason, flags,
                                appcompat_data, appcompat_size, sxs_data, sxs_size,
                                fusion_flags, layer_flags, NULL, NULL, NULL);
}

BOOL WINAPI ApphelpChpeModSettingsFromQueryResult(HSDB hsdb, PSDBQUERYRESULT query,
                                                  LPCWSTR module_name, DWORD flags,
                                                  PVOID *settings_out, DWORD *size_out)
{
    TRACE("(%p, %p, %s, %#lx, %p, %p)\n", hsdb, query, debugstr_w(module_name),
          flags, settings_out, size_out);
    if (settings_out) *settings_out = NULL;
    if (size_out) *size_out = 0;
    return FALSE;
}

BOOL WINAPI ApphelpCreateAppcompatData(LPCWSTR exe_path, LPCWSTR layers, LPCWSTR env,
                                       DWORD flags, PVOID *data_out, DWORD *size_out)
{
    SDBQUERYRESULT qr;

    TRACE("(%s, %s, %p, %#lx, %p, %p)\n", debugstr_w(exe_path), debugstr_w(layers),
          env, flags, data_out, size_out);

    if (!data_out || !size_out)
        return FALSE;

    memset(&qr, 0, sizeof(qr));
    return SdbPackAppCompatData(NULL, &qr, data_out, size_out);
}

BOOL WINAPI ApphelpFixMsiPackage(const GUID *db_guid, const GUID *pkg_guid, LPCWSTR msi_path,
                                 LPCWSTR mst_path, DWORD flags)
{
    TRACE("(%s, %s, %s, %s, %#lx)\n", debugstr_guid(db_guid), debugstr_guid(pkg_guid),
          debugstr_w(msi_path), debugstr_w(mst_path), flags);
    return TRUE;
}

BOOL WINAPI ApphelpFixMsiPackageExe(const GUID *db_guid, const GUID *pkg_guid, LPCWSTR action_name,
                                    LPCWSTR env, DWORD flags)
{
    TRACE("(%s, %s, %s, %p, %#lx)\n", debugstr_guid(db_guid), debugstr_guid(pkg_guid),
          debugstr_w(action_name), env, flags);
    return TRUE;
}

BOOL WINAPI ApphelpFreeFileAttributes(PATTRINFO attr_info)
{
    return SdbFreeFileAttributes(attr_info);
}

BOOL WINAPI ApphelpGetFileAttributes(LPCWSTR path, PATTRINFO *attr_info, LPDWORD attr_count)
{
    return SdbGetFileAttributes(path, attr_info, attr_count);
}

BOOL WINAPI ApphelpGetMsiProperties(PVOID props)
{
    TRACE("(%p)\n", props);
    return FALSE;
}

BOOL WINAPI ApphelpGetNTVDMInfo(LPCWSTR exe_path, LPCWSTR module_name, LPCWSTR env,
                                DWORD flags, PVOID ntvdm_info, DWORD info_size,
                                DWORD *out_flags, PVOID reserved)
{
    TRACE("(%s, %s, %#lx, %p, %lu)\n", debugstr_w(exe_path), debugstr_w(module_name),
          flags, ntvdm_info, info_size);
    if (ntvdm_info && info_size)
        memset(ntvdm_info, 0, info_size);
    if (out_flags)
        *out_flags = 0;
    return FALSE;
}

DWORD WINAPI ApphelpGetShimDebugLevel(void)
{
    return g_shim_debug_level;
}

BOOL WINAPI ApphelpIsPortMonAllowed(LPCWSTR port_monitor)
{
    TRACE("(%s)\n", debugstr_w(port_monitor));
    return TRUE;
}

BOOL WINAPI ApphelpNotifyPcaOfProblem(LPCWSTR path, DWORD problem_id)
{
    TRACE("(%s, %#lx)\n", debugstr_w(path), problem_id);
    return TRUE;
}

BOOL WINAPI ApphelpParseModuleData(PVOID data, DWORD size, PVOID *out1, DWORD *out2,
                                   PVOID *out3, DWORD *out4, PVOID *out5, DWORD *out6)
{
    TRACE("(%p, %lu)\n", data, size);
    if (out1) *out1 = NULL;
    if (out2) *out2 = 0;
    if (out3) *out3 = NULL;
    if (out4) *out4 = 0;
    if (out5) *out5 = NULL;
    if (out6) *out6 = 0;
    return FALSE;
}

BOOL WINAPI ApphelpQueryModSettingsAlloc(LPCWSTR module_path, DWORD flags,
                                         PVOID *settings_out, DWORD *size_out)
{
    TRACE("(%s, %#lx, %p, %p)\n", debugstr_w(module_path), flags, settings_out, size_out);
    if (settings_out) *settings_out = NULL;
    if (size_out) *size_out = 0;
    return FALSE;
}

BOOL WINAPI ApphelpQueryModuleDataEx(LPCWSTR module_path, DWORD flags, PVOID *data_out,
                                     DWORD *size_out, DWORD *mod_type, PVOID reserved1,
                                     PVOID reserved2)
{
    TRACE("(%s, %#lx, %p, %p, %p)\n", debugstr_w(module_path), flags, data_out, size_out, mod_type);
    if (data_out) *data_out = NULL;
    if (size_out) *size_out = 0;
    if (mod_type) *mod_type = 0;
    return FALSE;
}

BOOL WINAPI ApphelpQueryModuleData(LPCWSTR module_path, DWORD flags, PVOID *data_out,
                                   DWORD *size_out, DWORD *mod_type)
{
    return ApphelpQueryModuleDataEx(module_path, flags, data_out, size_out, mod_type, NULL, NULL);
}

BOOL WINAPI ApphelpShowDialog(PAPPHELP_DATA data, DWORD *result)
{
    TRACE("(%p, %p)\n", data, result);
    if (result)
        *result = 0;
    return TRUE;
}

BOOL WINAPI ApphelpUpdateCacheEntry(LPCWSTR path, HANDLE hfile, DWORD flags, DWORD reason)
{
    TRACE("(%s, %p, %#lx, %#lx)\n", debugstr_w(path), hfile, flags, reason);
    return TRUE;
}

/* Shim Engine (SE_*) APIs */
DWORD WINAPI SE_GetMaxShimCount(void)
{
    return 0xFFFFFFFF;
}

DWORD WINAPI SE_GetShimCount(void)
{
    return 0;
}

BOOL WINAPI SE_GetShimId(LPCWSTR shim_name, DWORD *shim_id)
{
    TRACE("(%s, %p)\n", debugstr_w(shim_name), shim_id);
    if (shim_id)
        *shim_id = 0;
    return FALSE;
}

BOOL WINAPI SE_IsShimDll(PVOID base_addr)
{
    TRACE("(%p)\n", base_addr);
    return FALSE;
}

BOOL WINAPI SE_InitializeEngine(PVOID appcompat_data, PVOID exe_info, DWORD flags)
{
    TRACE("(%p, %p, %#lx)\n", appcompat_data, exe_info, flags);
    return TRUE;
}

BOOL WINAPI SE_InstallBeforeInit(void)
{
    TRACE("()\n");
    return TRUE;
}

BOOL WINAPI SE_InstallAfterInit(LPCWSTR exe_path, PVOID appcompat_data)
{
    TRACE("(%s, %p)\n", debugstr_w(exe_path), appcompat_data);
    return TRUE;
}

void WINAPI SE_DllLoaded(PVOID ldr_entry)
{
    TRACE("(%p)\n", ldr_entry);
}

void WINAPI SE_DllUnloaded(PVOID ldr_entry)
{
    TRACE("(%p)\n", ldr_entry);
}

void WINAPI SE_LdrEntryRemoved(PVOID ldr_entry)
{
    TRACE("(%p)\n", ldr_entry);
}

BOOL WINAPI SE_LdrResolveDllName(PVOID ldr_entry, LPWSTR buf, DWORD buf_len)
{
    TRACE("(%p, %p, %lu)\n", ldr_entry, buf, buf_len);
    if (buf && buf_len)
        buf[0] = 0;
    return FALSE;
}

void WINAPI SE_ProcessDying(void)
{
    TRACE("()\n");
}

void WINAPI SE_ShimDllLoaded(PVOID ldr_entry)
{
    TRACE("(%p)\n", ldr_entry);
}

PVOID WINAPI SE_GetHookAPIs(LPCSTR cmd_line, LPCWSTR shim_name, LPDWORD hook_count)
{
    TRACE("(%s, %s, %p)\n", debugstr_a(cmd_line), debugstr_w(shim_name), hook_count);
    if (hook_count)
        *hook_count = 0;
    return NULL;
}

BOOL WINAPI SE_AddHookset(PVOID hooks, DWORD count, LPCWSTR module_name, DWORD flags)
{
    TRACE("(%p, %lu, %s, %#lx)\n", hooks, count, debugstr_w(module_name), flags);
    return FALSE;
}

BOOL WINAPI SE_DynamicShim(LPCWSTR exe_path, HSDB hsdb, PSDBQUERYRESULT query,
                           LPCSTR shim_dll, DWORD flags)
{
    TRACE("(%s, %p, %p, %s, %#lx)\n", debugstr_w(exe_path), hsdb, query,
          debugstr_a(shim_dll), flags);
    return TRUE;
}

FARPROC WINAPI SE_GetProcAddressForCaller(HMODULE hmod, LPCSTR proc_name, FARPROC orig_proc,
                                          PVOID caller_addr, DWORD flags)
{
    TRACE("(%p, %s, %p, %p, %#lx)\n", hmod,
          (((ULONG_PTR)proc_name >> 16) == 0) ? "(ordinal)" : debugstr_a(proc_name),
          orig_proc, caller_addr, flags);
    if (orig_proc)
        return orig_proc;
    return GetProcAddress(hmod, proc_name);
}

FARPROC WINAPI SE_GetProcAddressIgnoreIncExc(HMODULE hmod, LPCSTR proc_name)
{
    return GetProcAddress(hmod, proc_name);
}

void WINAPI SE_GetProcAddressLoad(PVOID ldr_entry)
{
    TRACE("(%p)\n", ldr_entry);
}

PVOID WINAPI SE_LookupAddress(PVOID addr, PVOID *module_base, DWORD flags)
{
    TRACE("(%p, %p, %#lx)\n", addr, module_base, flags);
    if (module_base)
        *module_base = NULL;
    return NULL;
}

BOOL WINAPI SE_LookupCaller(PVOID caller_addr, PVOID *caller_info)
{
    TRACE("(%p, %p)\n", caller_addr, caller_info);
    if (caller_info)
        *caller_info = NULL;
    return FALSE;
}

BOOL WINAPI SE_CALLBACK_AddHook(PVOID hook_fn, PVOID target_fn, DWORD id, LPCWSTR name, DWORD flags)
{
    TRACE("(%p, %p, %lu, %s, %#lx)\n", hook_fn, target_fn, id, debugstr_w(name), flags);
    return FALSE;
}

PVOID WINAPI SE_CALLBACK_Lookup(PVOID target_fn, DWORD id)
{
    TRACE("(%p, %lu)\n", target_fn, id);
    return target_fn;
}

BOOL WINAPI SE_COM_AddHook(const GUID *clsid, const GUID *iid, DWORD vtable_idx,
                           PVOID hook_fn, DWORD flags)
{
    TRACE("(%s, %s, %lu, %p, %#lx)\n", debugstr_guid(clsid), debugstr_guid(iid),
          vtable_idx, hook_fn, flags);
    return FALSE;
}

BOOL WINAPI SE_COM_AddServer(LPCWSTR server_name, DWORD flags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(server_name), flags);
    return FALSE;
}

BOOL WINAPI SE_COM_HookInterface(const GUID *clsid, const GUID *iid, PVOID *iface, DWORD flags)
{
    TRACE("(%s, %s, %p, %#lx)\n", debugstr_guid(clsid), debugstr_guid(iid), iface, flags);
    return TRUE;
}

BOOL WINAPI SE_COM_HookObject(const GUID *clsid, const GUID *iid, PVOID *obj, DWORD ctx, DWORD flags)
{
    TRACE("(%s, %s, %p, %#lx, %#lx)\n", debugstr_guid(clsid), debugstr_guid(iid), obj, ctx, flags);
    return TRUE;
}

PVOID WINAPI SE_COM_Lookup(const GUID *clsid, const GUID *iid, DWORD vtable_idx)
{
    TRACE("(%s, %s, %lu)\n", debugstr_guid(clsid), debugstr_guid(iid), vtable_idx);
    return NULL;
}

BOOL WINAPI SE_WINRT_AddHook(LPCWSTR class_name, const GUID *iid, DWORD vtable_idx,
                             PVOID hook_fn, DWORD flags)
{
    TRACE("(%s, %s, %lu, %p, %#lx)\n", debugstr_w(class_name), debugstr_guid(iid),
          vtable_idx, hook_fn, flags);
    return FALSE;
}

BOOL WINAPI SE_WINRT_HookObject(LPCWSTR class_name, const GUID *iid, PVOID *obj)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(class_name), debugstr_guid(iid), obj);
    return TRUE;
}

void WINAPIV SE_ShimDPF(DWORD level, LPCSTR shim_name, LPCSTR fmt, ...)
{
    TRACE("(%lu, %s, %s, ...)\n", level, debugstr_a(shim_name), debugstr_a(fmt));
}

/* Shim Cache & Debug Print APIs */
BOOL WINAPIV ShimDbgPrint(DWORD level, LPCSTR fn, LPCSTR fmt, ...)
{
    return FALSE;
}

BOOL WINAPI ShimFlushCache(HWND hwnd, HINSTANCE instance, LPCSTR cmdline, int cmd)
{
    TRACE("(%p, %p, %s, %d)\n", hwnd, instance, debugstr_a(cmdline), cmd);
    return TRUE;
}

BOOL WINAPI ShimDumpCache(HWND hwnd, HINSTANCE instance, LPCSTR cmdline, int cmd)
{
    TRACE("(%p, %p, %s, %d)\n", hwnd, instance, debugstr_a(cmdline), cmd);
    return TRUE;
}

/* x86-only DWM 8-bit and 16-bit compatibility callouts */
#ifdef __i386__
LONG WINAPI DWM8And16Bit_ChangeDisplaySettingsExW_CallOut(LPCWSTR device, PVOID devmode,
                                                           HWND hwnd, DWORD flags, PVOID lparam)
{
    TRACE("(%s, %p, %p, %#lx, %p)\n", debugstr_w(device), devmode, hwnd, flags, lparam);
    return 0; /* DISP_CHANGE_SUCCESSFUL */
}

HRESULT WINAPI DWM8And16Bit_DirectDrawCreateEx_CallOut(PVOID params)
{
    TRACE("(%p)\n", params);
    return S_OK;
}

HRESULT WINAPI DWM8And16Bit_DirectDrawCreate_CallOut(PVOID params)
{
    TRACE("(%p)\n", params);
    return S_OK;
}

BOOL WINAPI DWM8And16Bit_EnumDisplaySettingsExW_CallOut(LPCWSTR device, DWORD mode_num,
                                                        PVOID devmode, DWORD flags)
{
    TRACE("(%s, %lu, %p, %#lx)\n", debugstr_w(device), mode_num, devmode, flags);
    return FALSE;
}

BOOL WINAPI DWM8And16Bit_IsShimApplied_CallOut(void)
{
    return FALSE;
}

void WINAPI DWM8And16Bit_RestoreDisplayMode_CallOut(void)
{
    TRACE("()\n");
}
#endif
