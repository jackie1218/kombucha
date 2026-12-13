/*
 * Application Verifier Core (vrfcore.dll)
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(vrfcore);

#define VRFCORE_LAYER_PROPS_MAGIC 0x56524650 /* 'VRFP' */

struct vrfcore_layer_props
{
    DWORD magic;
    GUID guid;
    WCHAR name[64];
};

static DWORD recursion_tls_slot = TLS_OUT_OF_INDEXES;
static BOOL chain_duplicate_hooks = FALSE;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(instance);
        recursion_tls_slot = TlsAlloc();
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved && recursion_tls_slot != TLS_OUT_OF_INDEXES)
        {
            TlsFree(recursion_tls_slot);
            recursion_tls_slot = TLS_OUT_OF_INDEXES;
        }
        break;
    }
    return TRUE;
}

DWORD WINAPI AVrfAPILookupCallback(void *base, const char *dll_name, const char *func_name, void **thunk)
{
    FIXME("(%p, %s, %s, %p) stub\n", base, debugstr_a(dll_name), debugstr_a(func_name), thunk);
    if (!dll_name || !func_name || !thunk)
        return ERROR_INVALID_PARAMETER;
    *thunk = NULL;
    return ERROR_NOT_SUPPORTED;
}

BOOL WINAPI VerifierAreStaticDllsInitialized(void)
{
    TRACE("()\n");
    return TRUE;
}

BOOL WINAPI VerifierChainDuplicateHooks(BOOL enable)
{
    BOOL prev = chain_duplicate_hooks;
    TRACE("(%d)\n", enable);
    chain_duplicate_hooks = !!enable;
    return prev;
}

DWORD WINAPI VerifierCloseLayerProperties(HANDLE handle)
{
    struct vrfcore_layer_props *props = handle;

    TRACE("(%p)\n", handle);
    if (!props || props->magic != VRFCORE_LAYER_PROPS_MAGIC)
        return ERROR_INVALID_PARAMETER;
    props->magic = 0;
    HeapFree(GetProcessHeap(), 0, props);
    return ERROR_SUCCESS;
}

DWORD WINAPI VerifierConfigureStopOptions(ULONG options)
{
    FIXME("(%#lx) stub\n", options);
    return ERROR_SUCCESS;
}

DWORD WINAPI VerifierCreateLayerProperties(const GUID *layer_guid, const WCHAR *name, HANDLE *handle)
{
    struct vrfcore_layer_props *props;

    TRACE("(%s, %s, %p)\n", debugstr_guid(layer_guid), debugstr_w(name), handle);
    if (!handle)
        return ERROR_INVALID_PARAMETER;

    props = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*props));
    if (!props)
        return ERROR_OUTOFMEMORY;

    props->magic = VRFCORE_LAYER_PROPS_MAGIC;
    if (layer_guid)
        props->guid = *layer_guid;
    if (name)
        lstrcpynW(props->name, name, ARRAY_SIZE(props->name));
    *handle = props;
    return ERROR_SUCCESS;
}

DWORD WINAPI VerifierDisableFaultInjectionExclusionRange(ULONG class_id, void *start_addr, void *end_addr)
{
    FIXME("(%lu, %p, %p) stub\n", class_id, start_addr, end_addr);
    return ERROR_SUCCESS;
}

DWORD WINAPI VerifierDisableFaultInjectionTargetRange(ULONG class_id, void *start_addr, void *end_addr)
{
    FIXME("(%lu, %p, %p) stub\n", class_id, start_addr, end_addr);
    return ERROR_SUCCESS;
}

DWORD WINAPI VerifierDisableLayer(const GUID *provider_guid, const WCHAR *layer_name)
{
    FIXME("(%s, %s) stub\n", debugstr_guid(provider_guid), debugstr_w(layer_name));
    return ERROR_SUCCESS;
}

NTSTATUS WINAPI VerifierDisableVerifier(const WCHAR *target, ULONG flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(target), flags);
    return STATUS_SUCCESS;
}

DWORD WINAPI VerifierEnableFaultInjectionExclusionRange(ULONG class_id, void *start_addr, void *end_addr)
{
    FIXME("(%lu, %p, %p) stub\n", class_id, start_addr, end_addr);
    return ERROR_SUCCESS;
}

DWORD WINAPI VerifierEnableFaultInjectionTargetRange(ULONG class_id, void *start_addr, void *end_addr)
{
    FIXME("(%lu, %p, %p) stub\n", class_id, start_addr, end_addr);
    return ERROR_SUCCESS;
}

DWORD WINAPI VerifierEnableLayer(const GUID *provider_guid, const WCHAR *layer_name)
{
    FIXME("(%s, %s) stub\n", debugstr_guid(provider_guid), debugstr_w(layer_name));
    return ERROR_NOT_SUPPORTED;
}

void * __cdecl VerifierGetAppCallerAddress(void *return_addr)
{
    TRACE("(%p)\n", return_addr);
    return return_addr;
}

NTSTATUS WINAPI VerifierGetInfoForException(void *addr, ULONG type, void *info, ULONG *size, ULONG *flags)
{
    FIXME("(%p, %lu, %p, %p, %p) stub\n", addr, type, info, size, flags);
    return STATUS_NOT_SUPPORTED;
}

DWORD WINAPI VerifierGetLoggingDirectory(WCHAR *buffer, DWORD length)
{
    FIXME("(%p, %lu) stub\n", buffer, length);
    if (!buffer || !length)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI VerifierGetRecursionTlsSlot(void)
{
    TRACE("() -> %lu\n", recursion_tls_slot);
    return recursion_tls_slot;
}

LONG WINAPI VerifierHandleVerifierStopException(void)
{
    TRACE("()\n");
    return EXCEPTION_CONTINUE_SEARCH;
}

BOOL WINAPI VerifierIsDllEntryActive(void **base)
{
    TRACE("(%p)\n", base);
    if (base)
        *base = NULL;
    return FALSE;
}

BOOL WINAPI VerifierIsInsideVerifierStop(void)
{
    TRACE("()\n");
    return FALSE;
}

DWORD WINAPI VerifierIsLayerEnabled(const GUID *provider_guid, const WCHAR *layer_name, BOOL *enabled)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(provider_guid), debugstr_w(layer_name), enabled);
    if (!enabled)
        return ERROR_INVALID_PARAMETER;
    *enabled = FALSE;
    return ERROR_SUCCESS;
}

NTSTATUS WINAPI VerifierLdrGetProcedureAddress(HMODULE module, const ANSI_STRING *name, ULONG ordinal, void **proc)
{
    TRACE("(%p, %p, %lu, %p)\n", module, name, ordinal, proc);
    return LdrGetProcedureAddress(module, name, ordinal, proc);
}

DWORD WINAPI VerifierOpenLayerProperties(const GUID *layer_guid, const WCHAR *name, HANDLE *handle)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(layer_guid), debugstr_w(name), handle);
    return VerifierCreateLayerProperties(layer_guid, name, handle);
}

DWORD WINAPI VerifierQueryGlobalProperties(void *props, ULONG *size)
{
    FIXME("(%p, %p) stub\n", props, size);
    if (!size)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI VerifierQueryLayerBreak(HANDLE handle, void *break_info)
{
    FIXME("(%p, %p) stub\n", handle, break_info);
    if (!handle || !break_info)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI VerifierQueryLayerBreaks(HANDLE handle, void *breaks_info)
{
    FIXME("(%p, %p) stub\n", handle, breaks_info);
    if (!handle || !breaks_info)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI VerifierQueryLayerProperties(HANDLE handle, void *props)
{
    FIXME("(%p, %p) stub\n", handle, props);
    if (!handle || !props)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI VerifierQueryLayerProperty(HANDLE handle, void *prop)
{
    FIXME("(%p, %p) stub\n", handle, prop);
    if (!handle || !prop)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI VerifierQueryRegisteredLayers(void *layers, ULONG *count)
{
    FIXME("(%p, %p) stub\n", layers, count);
    if (!count)
        return ERROR_INVALID_PARAMETER;
    *count = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI VerifierRegisterFaultInjectProvider(ULONG class_id, void *provider)
{
    FIXME("(%lu, %p) stub\n", class_id, provider);
    if (!provider)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI VerifierRegisterLayer(HMODULE module, void *layer_descriptor)
{
    FIXME("(%p, %p) stub\n", module, layer_descriptor);
    if (!layer_descriptor)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI VerifierRegisterLayerEx(HMODULE module, void *layer_descriptor, ULONG flags)
{
    FIXME("(%p, %p, %#lx) stub\n", module, layer_descriptor, flags);
    if (!layer_descriptor)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

NTSTATUS WINAPI VerifierRegisterProvider(HMODULE module, void *provider_descriptor)
{
    FIXME("(%p, %p) stub\n", module, provider_descriptor);
    if (!provider_descriptor)
        return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

DWORD WINAPI VerifierResetFaultInjectionAddressRanges(ULONG flags)
{
    TRACE("(%#lx)\n", flags);
    return ERROR_SUCCESS;
}

DWORD WINAPI VerifierSetAPIClassName(ULONG class_id, const WCHAR *name)
{
    FIXME("(%lu, %s) stub\n", class_id, debugstr_w(name));
    if (!name)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI VerifierSetFaultInjectionProbability(ULONG class_id, ULONG probability)
{
    FIXME("(%lu, %lu) stub\n", class_id, probability);
    if (probability > 1000000)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

void WINAPI VerifierSetFaultInjectionSeed(ULONG seed)
{
    FIXME("(%#lx) stub\n", seed);
}

DWORD WINAPI VerifierSetLayerBreak(HANDLE handle, void *break_info)
{
    FIXME("(%p, %p) stub\n", handle, break_info);
    if (!handle || !break_info)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI VerifierSetLayerProperty(HANDLE handle, void *prop)
{
    FIXME("(%p, %p) stub\n", handle, prop);
    if (!handle || !prop)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

BOOL WINAPI VerifierShouldFaultInject(ULONG class_id, void *caller)
{
    TRACE("(%lu, %p) -> FALSE\n", class_id, caller);
    return FALSE;
}

void __cdecl VerifierStopMessageEx(void *layer, ULONG_PTR code, const char *message,
        ULONG_PTR param1, const char *desc1, ULONG_PTR param2, const char *desc2,
        ULONG_PTR param3, ...)
{
    WARN("(%p, %#Ix, %s, %#Ix, %s, %#Ix, %s, %#Ix, ...)\n",
         layer, code, debugstr_a(message), param1, debugstr_a(desc1),
         param2, debugstr_a(desc2), param3);
}

DWORD WINAPI VerifierSuspendFaultInjection(ULONG milliseconds)
{
    TRACE("(%lu)\n", milliseconds);
    return ERROR_SUCCESS;
}

void * WINAPI VerifierTlsGetValue(DWORD slot)
{
    TRACE("(%lu)\n", slot);
    return TlsGetValue(slot);
}

BOOL WINAPI VerifierTlsSetValue(DWORD slot, void *value)
{
    TRACE("(%lu, %p)\n", slot, value);
    return TlsSetValue(slot, value);
}

DWORD WINAPI VerifierUnregisterLayer(HMODULE module, void *layer_descriptor)
{
    FIXME("(%p, %p) stub\n", module, layer_descriptor);
    return ERROR_SUCCESS;
}
