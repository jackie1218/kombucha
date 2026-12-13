/*
 * User Mode Power Dependency Coordinator (umpdc.dll)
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winternl.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(umpdc);

#define UMPDC_HANDLE_MAGIC 0x554d5044

struct umpdc_handle
{
    DWORD magic;
    DWORD kind;
    LONG  refcount;
    GUID  guid;
};

static struct umpdc_handle *alloc_handle(DWORD kind, const GUID *guid)
{
    struct umpdc_handle *h = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*h));
    if (!h)
        return NULL;
    h->magic = UMPDC_HANDLE_MAGIC;
    h->kind = kind;
    h->refcount = 1;
    if (guid)
        h->guid = *guid;
    return h;
}

static NTSTATUS free_handle(void *ptr)
{
    struct umpdc_handle *h = ptr;
    if (!h || h->magic != UMPDC_HANDLE_MAGIC)
        return STATUS_INVALID_HANDLE;
    h->magic = 0;
    HeapFree(GetProcessHeap(), 0, h);
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      PdcRwLockInitialize (umpdc.@)
 */
void WINAPI PdcRwLockInitialize(SRWLOCK *lock)
{
    TRACE("(%p)\n", lock);
    if (lock)
        InitializeSRWLock(lock);
}

/***********************************************************************
 *      PdcAcquireRwLockExclusive (umpdc.@)
 */
void WINAPI PdcAcquireRwLockExclusive(SRWLOCK *lock)
{
    TRACE("(%p)\n", lock);
    if (lock)
        AcquireSRWLockExclusive(lock);
}

/***********************************************************************
 *      PdcReleaseRwLockExclusive (umpdc.@)
 */
void WINAPI PdcReleaseRwLockExclusive(SRWLOCK *lock)
{
    TRACE("(%p)\n", lock);
    if (lock)
        ReleaseSRWLockExclusive(lock);
}

/***********************************************************************
 *      PdcAllocate (umpdc.@)
 */
void *WINAPI PdcAllocate(ULONG type, SIZE_T size, ULONG tag)
{
    TRACE("(%#lx, %Iu, %#lx)\n", type, size, tag);
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
}

/***********************************************************************
 *      PdcFree (umpdc.@)
 */
void WINAPI PdcFree(void *ptr)
{
    TRACE("(%p)\n", ptr);
    if (ptr)
        HeapFree(GetProcessHeap(), 0, ptr);
}

/***********************************************************************
 *      PdcSleep (umpdc.@)
 */
void WINAPI PdcSleep(DWORD ms)
{
    TRACE("(%lu)\n", ms);
    Sleep(ms);
}

/***********************************************************************
 *      PdcActivationClientRegister (umpdc.@)
 */
DWORD WINAPI PdcActivationClientRegister(const GUID *client_id, void **handle)
{
    struct umpdc_handle *h;
    TRACE("(%s, %p)\n", debugstr_guid(client_id), handle);
    if (!handle)
        return ERROR_INVALID_PARAMETER;
    h = alloc_handle(1, client_id);
    if (!h)
        return ERROR_OUTOFMEMORY;
    *handle = h;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      PdcActivationClientUnregister (umpdc.@)
 */
DWORD WINAPI PdcActivationClientUnregister(void *handle)
{
    TRACE("(%p)\n", handle);
    return free_handle(handle) == STATUS_SUCCESS ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      PdcActivationClientActivityRequest (umpdc.@)
 */
DWORD WINAPI PdcActivationClientActivityRequest(void *handle, BOOL active, ULONG flags)
{
    TRACE("(%p, %d, %#lx)\n", handle, active, flags);
    if (!handle)
        return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      PdcNotificationClientRegister (umpdc.@)
 */
DWORD WINAPI PdcNotificationClientRegister(const GUID *client_id, void *callback,
                                           void *context, void **handle)
{
    struct umpdc_handle *h;
    TRACE("(%s, %p, %p, %p)\n", debugstr_guid(client_id), callback, context, handle);
    if (!handle)
        return ERROR_INVALID_PARAMETER;
    h = alloc_handle(2, client_id);
    if (!h)
        return ERROR_OUTOFMEMORY;
    *handle = h;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      PdcNotificationClientUnregister (umpdc.@)
 */
DWORD WINAPI PdcNotificationClientUnregister(void *handle)
{
    TRACE("(%p)\n", handle);
    return free_handle(handle) == STATUS_SUCCESS ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      PdcNotificationClientAcknowledge (umpdc.@)
 */
DWORD WINAPI PdcNotificationClientAcknowledge(void *handle, ULONG seq)
{
    TRACE("(%p, %lu)\n", handle, seq);
    return handle ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      PdcPortOpen (umpdc.@)
 */
NTSTATUS WINAPI PdcPortOpen(void *name, void *callback, ULONG flags, void *context,
                            ULONG max_msg_len, void *security_qos, ULONG version, void **port)
{
    struct umpdc_handle *h;
    FIXME("(%p, %p, %#lx, %p, %lu, %p, %lu, %p) stub\n", name, callback, flags,
          context, max_msg_len, security_qos, version, port);
    if (!port)
        return STATUS_INVALID_PARAMETER;
    h = alloc_handle(3, NULL);
    if (!h)
        return STATUS_NO_MEMORY;
    *port = h;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      PdcPortClose (umpdc.@)
 */
NTSTATUS WINAPI PdcPortClose(void *port)
{
    TRACE("(%p)\n", port);
    return free_handle(port);
}

/***********************************************************************
 *      PdcPortSendMessage (umpdc.@)
 */
NTSTATUS WINAPI PdcPortSendMessage(void *port, void *msg, ULONG len)
{
    FIXME("(%p, %p, %lu) stub\n", port, msg, len);
    return port ? STATUS_SUCCESS : STATUS_INVALID_HANDLE;
}

/***********************************************************************
 *      PdcPortSendMessageSynchronously (umpdc.@)
 */
NTSTATUS WINAPI PdcPortSendMessageSynchronously(void *port, void *msg, ULONG len)
{
    FIXME("(%p, %p, %lu) stub\n", port, msg, len);
    return port ? STATUS_SUCCESS : STATUS_INVALID_HANDLE;
}

/***********************************************************************
 *      PdcPpmProfileClientRegister (umpdc.@)
 */
DWORD WINAPI PdcPpmProfileClientRegister(const GUID *profile_id, void **handle)
{
    struct umpdc_handle *h;
    TRACE("(%s, %p)\n", debugstr_guid(profile_id), handle);
    if (!handle)
        return ERROR_INVALID_PARAMETER;
    h = alloc_handle(4, profile_id);
    if (!h)
        return ERROR_OUTOFMEMORY;
    *handle = h;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      PdcPpmProfileClientUnregister (umpdc.@)
 */
DWORD WINAPI PdcPpmProfileClientUnregister(void *handle)
{
    TRACE("(%p)\n", handle);
    return free_handle(handle) == STATUS_SUCCESS ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      PdcPpmProfileEnable (umpdc.@)
 */
DWORD WINAPI PdcPpmProfileEnable(void *handle)
{
    TRACE("(%p)\n", handle);
    return handle ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      PdcPpmProfileDisable (umpdc.@)
 */
DWORD WINAPI PdcPpmProfileDisable(void *handle)
{
    TRACE("(%p)\n", handle);
    return handle ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      PdcResiliencyClientRegister (umpdc.@)
 */
DWORD WINAPI PdcResiliencyClientRegister(const GUID *client_id, void *callback,
                                         void *context, void **handle)
{
    struct umpdc_handle *h;
    TRACE("(%s, %p, %p, %p)\n", debugstr_guid(client_id), callback, context, handle);
    if (!handle)
        return ERROR_INVALID_PARAMETER;
    h = alloc_handle(5, client_id);
    if (!h)
        return ERROR_OUTOFMEMORY;
    *handle = h;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      PdcResiliencyClientUnregister (umpdc.@)
 */
DWORD WINAPI PdcResiliencyClientUnregister(void *handle)
{
    TRACE("(%p)\n", handle);
    return free_handle(handle) == STATUS_SUCCESS ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      PdcResiliencyClientAcknowledge (umpdc.@)
 */
DWORD WINAPI PdcResiliencyClientAcknowledge(void *handle, ULONG seq, ULONG flags)
{
    TRACE("(%p, %lu, %#lx)\n", handle, seq, flags);
    return handle ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      PdcSignalClientRegister (umpdc.@)
 */
DWORD WINAPI PdcSignalClientRegister(const GUID *client_id, void **handle)
{
    struct umpdc_handle *h;
    TRACE("(%s, %p)\n", debugstr_guid(client_id), handle);
    if (!handle)
        return ERROR_INVALID_PARAMETER;
    h = alloc_handle(6, client_id);
    if (!h)
        return ERROR_OUTOFMEMORY;
    *handle = h;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      PdcSignalClientUnregister (umpdc.@)
 */
DWORD WINAPI PdcSignalClientUnregister(void *handle)
{
    TRACE("(%p)\n", handle);
    return free_handle(handle) == STATUS_SUCCESS ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      PdcSignalClientPulse (umpdc.@)
 */
DWORD WINAPI PdcSignalClientPulse(void *handle, ULONG flags)
{
    TRACE("(%p, %#lx)\n", handle, flags);
    return handle ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      PdcSignalClientSetActive (umpdc.@)
 */
DWORD WINAPI PdcSignalClientSetActive(void *handle, BOOL active, ULONG flags)
{
    TRACE("(%p, %d, %#lx)\n", handle, active, flags);
    return handle ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      PdcTaskClientRegister (umpdc.@)
 */
DWORD WINAPI PdcTaskClientRegister(const GUID *client_id, void **handle)
{
    struct umpdc_handle *h;
    TRACE("(%s, %p)\n", debugstr_guid(client_id), handle);
    if (!handle)
        return ERROR_INVALID_PARAMETER;
    h = alloc_handle(7, client_id);
    if (!h)
        return ERROR_OUTOFMEMORY;
    *handle = h;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      PdcTaskClientUnregister (umpdc.@)
 */
DWORD WINAPI PdcTaskClientUnregister(void *handle)
{
    TRACE("(%p)\n", handle);
    return free_handle(handle) == STATUS_SUCCESS ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      PdcTaskClientRequest (umpdc.@)
 */
DWORD WINAPI PdcTaskClientRequest(void *handle, BOOL active)
{
    TRACE("(%p, %d)\n", handle, active);
    return handle ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      Pdcv2ActivationClientRegister (umpdc.@)
 */
DWORD WINAPI Pdcv2ActivationClientRegister(const GUID *client_id, void *callback, void **handle)
{
    struct umpdc_handle *h;
    TRACE("(%s, %p, %p)\n", debugstr_guid(client_id), callback, handle);
    if (!handle)
        return ERROR_INVALID_PARAMETER;
    h = alloc_handle(8, client_id);
    if (!h)
        return ERROR_OUTOFMEMORY;
    *handle = h;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      Pdcv2ActivationClientUnregister (umpdc.@)
 */
DWORD WINAPI Pdcv2ActivationClientUnregister(void *handle)
{
    TRACE("(%p)\n", handle);
    return free_handle(handle) == STATUS_SUCCESS ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      Pdcv2ActivationClientActivate (umpdc.@)
 */
DWORD WINAPI Pdcv2ActivationClientActivate(void *handle, void *arg2, void *arg3,
                                           ULONG timeout, void *arg5, void *arg6,
                                           ULONG flags, void *arg8)
{
    TRACE("(%p, %p, %p, %lu, %p, %p, %#lx, %p)\n", handle, arg2, arg3, timeout, arg5, arg6, flags, arg8);
    return handle ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      Pdcv2ActivationClientDeactivate (umpdc.@)
 */
DWORD WINAPI Pdcv2ActivationClientDeactivate(void *handle)
{
    TRACE("(%p)\n", handle);
    return handle ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      Pdcv2ActivationClientRenewActivation (umpdc.@)
 */
DWORD WINAPI Pdcv2ActivationClientRenewActivation(void *handle, ULONG timeout, void *arg3)
{
    TRACE("(%p, %lu, %p)\n", handle, timeout, arg3);
    return handle ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      Pdcv2ActivationClientSetBrokeredProcessId (umpdc.@)
 */
DWORD WINAPI Pdcv2ActivationClientSetBrokeredProcessId(void *handle, ULONG pid)
{
    TRACE("(%p, %lu)\n", handle, pid);
    return handle ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

/***********************************************************************
 *      SleepstudyHelperCreateLibrary (umpdc.@)
 */
NTSTATUS WINAPI SleepstudyHelperCreateLibrary(ULONG flags, void **lib_handle)
{
    struct umpdc_handle *h;
    TRACE("(%#lx, %p)\n", flags, lib_handle);
    if (!lib_handle)
        return STATUS_INVALID_PARAMETER;
    h = alloc_handle(10, NULL);
    if (!h)
        return STATUS_NO_MEMORY;
    *lib_handle = h;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      SleepstudyHelperCreateLibraryEx (umpdc.@)
 */
NTSTATUS WINAPI SleepstudyHelperCreateLibraryEx(const void *config, void **lib_handle)
{
    struct umpdc_handle *h;
    TRACE("(%p, %p)\n", config, lib_handle);
    if (!lib_handle)
        return STATUS_INVALID_PARAMETER;
    h = alloc_handle(10, NULL);
    if (!h)
        return STATUS_NO_MEMORY;
    *lib_handle = h;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      SleepstudyHelperDestroyLibrary (umpdc.@)
 */
NTSTATUS WINAPI SleepstudyHelperDestroyLibrary(void *lib_handle)
{
    TRACE("(%p)\n", lib_handle);
    return free_handle(lib_handle);
}

/***********************************************************************
 *      SleepstudyHelperCreateBlockerFromGuid (umpdc.@)
 */
NTSTATUS WINAPI SleepstudyHelperCreateBlockerFromGuid(void *lib_handle, const GUID *guid,
                                                      const void *parent, const void *name,
                                                      ULONG flags, void **builder_handle)
{
    struct umpdc_handle *h;
    TRACE("(%p, %s, %p, %p, %#lx, %p)\n", lib_handle, debugstr_guid(guid), parent, name, flags, builder_handle);
    if (!lib_handle || !builder_handle)
        return STATUS_INVALID_PARAMETER;
    h = alloc_handle(11, guid);
    if (!h)
        return STATUS_NO_MEMORY;
    *builder_handle = h;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      SleepstudyHelperBuildBlocker (umpdc.@)
 */
NTSTATUS WINAPI SleepstudyHelperBuildBlocker(void *builder_handle, void **blocker_handle)
{
    struct umpdc_handle *b = builder_handle, *h;
    TRACE("(%p, %p)\n", builder_handle, blocker_handle);
    if (!b || b->magic != UMPDC_HANDLE_MAGIC || !blocker_handle)
        return STATUS_INVALID_PARAMETER;
    h = alloc_handle(12, &b->guid);
    if (!h)
        return STATUS_NO_MEMORY;
    *blocker_handle = h;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      SleepstudyHelperDestroyBlocker (umpdc.@)
 */
NTSTATUS WINAPI SleepstudyHelperDestroyBlocker(void *blocker_handle)
{
    TRACE("(%p)\n", blocker_handle);
    return free_handle(blocker_handle);
}

/***********************************************************************
 *      SleepstudyHelperDestroyBlockerBuilder (umpdc.@)
 */
NTSTATUS WINAPI SleepstudyHelperDestroyBlockerBuilder(void *builder_handle)
{
    TRACE("(%p)\n", builder_handle);
    return free_handle(builder_handle);
}

/***********************************************************************
 *      SleepstudyHelperBlockerActiveReference (umpdc.@)
 */
NTSTATUS WINAPI SleepstudyHelperBlockerActiveReference(void *blocker_handle)
{
    struct umpdc_handle *h = blocker_handle;
    TRACE("(%p)\n", blocker_handle);
    if (!h || h->magic != UMPDC_HANDLE_MAGIC)
        return STATUS_INVALID_HANDLE;
    InterlockedIncrement(&h->refcount);
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      SleepstudyHelperBlockerActiveDereference (umpdc.@)
 */
NTSTATUS WINAPI SleepstudyHelperBlockerActiveDereference(void *blocker_handle)
{
    struct umpdc_handle *h = blocker_handle;
    TRACE("(%p)\n", blocker_handle);
    if (!h || h->magic != UMPDC_HANDLE_MAGIC)
        return STATUS_INVALID_HANDLE;
    InterlockedDecrement(&h->refcount);
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      SleepstudyHelperGetBlockerGuid (umpdc.@)
 */
NTSTATUS WINAPI SleepstudyHelperGetBlockerGuid(void *blocker_handle, GUID *guid)
{
    struct umpdc_handle *h = blocker_handle;
    TRACE("(%p, %p)\n", blocker_handle, guid);
    if (!h || h->magic != UMPDC_HANDLE_MAGIC || !guid)
        return STATUS_INVALID_PARAMETER;
    *guid = h->guid;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      SleepstudyHelperSetBlockerFriendlyName (umpdc.@)
 */
NTSTATUS WINAPI SleepstudyHelperSetBlockerFriendlyName(void *builder_handle, LPCWSTR name)
{
    TRACE("(%p, %s)\n", builder_handle, debugstr_w(name));
    return builder_handle ? STATUS_SUCCESS : STATUS_INVALID_HANDLE;
}

/***********************************************************************
 *      SleepstudyHelperSetBlockerParentHandle (umpdc.@)
 */
NTSTATUS WINAPI SleepstudyHelperSetBlockerParentHandle(void *builder_handle, void *parent)
{
    TRACE("(%p, %p)\n", builder_handle, parent);
    return builder_handle ? STATUS_SUCCESS : STATUS_INVALID_HANDLE;
}

/***********************************************************************
 *      SleepstudyHelperSetBlockerVisible (umpdc.@)
 */
NTSTATUS WINAPI SleepstudyHelperSetBlockerVisible(void *builder_handle, BOOL visible)
{
    TRACE("(%p, %d)\n", builder_handle, visible);
    return builder_handle ? STATUS_SUCCESS : STATUS_INVALID_HANDLE;
}
