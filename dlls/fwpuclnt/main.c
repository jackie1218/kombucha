/*
 * Implementation of Windows Filtering Platform (WFP) management functions
 *
 * Copyright 2009 Paul Chitescu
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
#include "winerror.h"
#include "mstcpip.h"
#include "ws2tcpip.h"
#include "wine/debug.h"

#include "fwpuclnt_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(fwpuclnt);

#define FWP_ENGINE_MAGIC 0x46575045 /* FWPE */
#define FWP_OBJ_MAGIC    0x4657504f /* FWPO */
#define MAX_ENGINES      64
#define MAX_HANDLES      256
#define MAX_OBJECTS      128

static CRITICAL_SECTION fwp_cs;
static CRITICAL_SECTION_DEBUG fwp_cs_debug =
{
    0, 0, &fwp_cs,
    { &fwp_cs_debug.ProcessLocksList, &fwp_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": fwp_cs") }
};
static CRITICAL_SECTION fwp_cs = { &fwp_cs_debug, -1, 0, 0, 0, 0 };

struct fwp_engine
{
    DWORD magic;
    DWORD flags;
    GUID session_key;
    BOOL in_txn;
    DWORD txn_flags;
    UINT32 options[FWPM_ENGINE_OPTION_MAX];
};

struct fwp_aux_handle
{
    DWORD magic;
    DWORD kind;
    HANDLE engine;
    BOOL done;
};

struct fwp_provider_entry
{
    BOOL in_use;
    HANDLE owner_session;
    BOOL dynamic;
    FWPM_PROVIDER0 data;
};

struct fwp_sublayer_entry
{
    BOOL in_use;
    HANDLE owner_session;
    BOOL dynamic;
    FWPM_SUBLAYER0 data;
};

struct fwp_callout_entry
{
    BOOL in_use;
    HANDLE owner_session;
    BOOL dynamic;
    FWPM_CALLOUT0 data;
};

struct fwp_filter_entry
{
    BOOL in_use;
    HANDLE owner_session;
    BOOL dynamic;
    FWPM_FILTER0 data;
};

struct fwp_pctx_entry
{
    BOOL in_use;
    HANDLE owner_session;
    BOOL dynamic;
    GUID key;
    UINT64 id;
};

static struct fwp_engine engines[MAX_ENGINES];
static struct fwp_aux_handle aux_handles[MAX_HANDLES];
static struct fwp_provider_entry providers[MAX_OBJECTS];
static struct fwp_sublayer_entry sublayers[MAX_OBJECTS];
static struct fwp_callout_entry callouts[MAX_OBJECTS];
static struct fwp_filter_entry filters[MAX_OBJECTS];
static struct fwp_pctx_entry pcontexts[MAX_OBJECTS];

static UINT64 next_filter_id = 0x10000;
static UINT32 next_callout_id = 0x1000;
static UINT64 next_pctx_id = 0x20000;

static struct fwp_engine *engine_lookup_locked(HANDLE handle)
{
    ULONG_PTR idx = (ULONG_PTR)handle - 0x2001;

    if (idx < MAX_ENGINES && engines[idx].magic == FWP_ENGINE_MAGIC)
        return &engines[idx];
    return NULL;
}

BOOL fwp_engine_is_valid(HANDLE engine)
{
    BOOL valid;

    EnterCriticalSection(&fwp_cs);
    valid = (engine_lookup_locked(engine) != NULL);
    LeaveCriticalSection(&fwp_cs);
    return valid;
}

HANDLE fwp_alloc_handle(DWORD kind, HANDLE engine)
{
    ULONG_PTR i;

    EnterCriticalSection(&fwp_cs);
    for (i = 0; i < MAX_HANDLES; i++)
    {
        if (!aux_handles[i].magic)
        {
            aux_handles[i].magic = FWP_OBJ_MAGIC;
            aux_handles[i].kind = kind;
            aux_handles[i].engine = engine;
            aux_handles[i].done = FALSE;
            LeaveCriticalSection(&fwp_cs);
            return (HANDLE)(i + 0x4001);
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return NULL;
}

BOOL fwp_free_handle(DWORD kind, HANDLE handle)
{
    ULONG_PTR idx = (ULONG_PTR)handle - 0x4001;

    EnterCriticalSection(&fwp_cs);
    if (idx < MAX_HANDLES && aux_handles[idx].magic == FWP_OBJ_MAGIC && aux_handles[idx].kind == kind)
    {
        memset(&aux_handles[idx], 0, sizeof(aux_handles[idx]));
        LeaveCriticalSection(&fwp_cs);
        return TRUE;
    }
    LeaveCriticalSection(&fwp_cs);
    return FALSE;
}

BOOL fwp_handle_is_valid(DWORD kind, HANDLE handle)
{
    ULONG_PTR idx = (ULONG_PTR)handle - 0x4001;
    BOOL valid;

    EnterCriticalSection(&fwp_cs);
    valid = (idx < MAX_HANDLES && aux_handles[idx].magic == FWP_OBJ_MAGIC && aux_handles[idx].kind == kind);
    LeaveCriticalSection(&fwp_cs);
    return valid;
}

static BOOL is_zero_guid(const GUID *g)
{
    static const GUID zero_guid = {0};
    return !g || !memcmp(g, &zero_guid, sizeof(GUID));
}

static void make_synthetic_guid(GUID *g, UINT64 seed)
{
    memset(g, 0, sizeof(*g));
    g->Data1 = (DWORD)(seed & 0xffffffff);
    g->Data2 = (WORD)((seed >> 32) & 0xffff);
    g->Data3 = 0x4000;
    g->Data4[0] = 0x80;
    g->Data4[7] = (BYTE)(seed & 0xff);
}

static void cleanup_dynamic_objects_locked(HANDLE engine)
{
    unsigned int i;

    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (providers[i].in_use && providers[i].dynamic && providers[i].owner_session == engine)
            providers[i].in_use = FALSE;
        if (sublayers[i].in_use && sublayers[i].dynamic && sublayers[i].owner_session == engine)
            sublayers[i].in_use = FALSE;
        if (callouts[i].in_use && callouts[i].dynamic && callouts[i].owner_session == engine)
            callouts[i].in_use = FALSE;
        if (filters[i].in_use && filters[i].dynamic && filters[i].owner_session == engine)
            filters[i].in_use = FALSE;
        if (pcontexts[i].in_use && pcontexts[i].dynamic && pcontexts[i].owner_session == engine)
            pcontexts[i].in_use = FALSE;
    }
}

/* Memory management */

void WINAPI FwpmFreeMemory0(void **mem)
{
    TRACE("(%p)\n", mem);

    if (mem && *mem)
    {
        HeapFree(GetProcessHeap(), 0, *mem);
        *mem = NULL;
    }
}

void WINAPI FwpsFreeMemory0(void **mem)
{
    FwpmFreeMemory0(mem);
}

/* Engine session management */

DWORD WINAPI FwpmEngineOpen0(const wchar_t *server_name, UINT32 auth_service,
                             void *auth_identity, const FWPM_SESSION0 *session,
                             HANDLE *engine_handle)
{
    ULONG_PTR i;

    TRACE("(%s, 0x%x, %p, %p, %p)\n", debugstr_w(server_name), auth_service, auth_identity, session, engine_handle);

    if (!engine_handle)
        return FWP_E_NULL_POINTER;

    *engine_handle = NULL;

    EnterCriticalSection(&fwp_cs);
    for (i = 0; i < MAX_ENGINES; i++)
    {
        if (!engines[i].magic)
        {
            memset(&engines[i], 0, sizeof(engines[i]));
            engines[i].magic = FWP_ENGINE_MAGIC;
            if (session)
            {
                engines[i].flags = session->flags;
                engines[i].session_key = session->sessionKey;
            }
            if (is_zero_guid(&engines[i].session_key))
                make_synthetic_guid(&engines[i].session_key, i + 1);
            *engine_handle = (HANDLE)(i + 0x2001);
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_OUT_OF_MEMORY;
}

DWORD WINAPI FwpmEngineClose0(HANDLE engine_handle)
{
    struct fwp_engine *eng;

    TRACE("(%p)\n", engine_handle);

    if (!engine_handle)
        return FWP_E_INVALID_HANDLE;

    EnterCriticalSection(&fwp_cs);
    eng = engine_lookup_locked(engine_handle);
    if (!eng)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    cleanup_dynamic_objects_locked(engine_handle);
    memset(eng, 0, sizeof(*eng));
    LeaveCriticalSection(&fwp_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmEngineGetOption0(HANDLE engine_handle, FWPM_ENGINE_OPTION option, FWP_VALUE0 **value)
{
    struct fwp_engine *eng;
    FWP_VALUE0 *val;

    TRACE("(%p, %d, %p)\n", engine_handle, option, value);

    if (!value)
        return FWP_E_NULL_POINTER;
    *value = NULL;

    if (option >= FWPM_ENGINE_OPTION_MAX)
        return FWP_E_INVALID_PARAMETER;

    EnterCriticalSection(&fwp_cs);
    eng = engine_lookup_locked(engine_handle);
    if (!eng)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }

    val = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*val));
    if (!val)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_OUT_OF_MEMORY;
    }
    val->type = FWP_UINT32;
    val->uint32 = eng->options[option];
    *value = val;
    LeaveCriticalSection(&fwp_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmEngineSetOption0(HANDLE engine_handle, FWPM_ENGINE_OPTION option, const FWP_VALUE0 *new_value)
{
    struct fwp_engine *eng;

    TRACE("(%p, %d, %p)\n", engine_handle, option, new_value);

    if (!new_value)
        return FWP_E_NULL_POINTER;
    if (option >= FWPM_ENGINE_OPTION_MAX)
        return FWP_E_INVALID_PARAMETER;

    EnterCriticalSection(&fwp_cs);
    eng = engine_lookup_locked(engine_handle);
    if (!eng)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    if (new_value->type == FWP_UINT32)
        eng->options[option] = new_value->uint32;
    LeaveCriticalSection(&fwp_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmEngineSetOption1(HANDLE engine_handle, FWPM_ENGINE_OPTION option, const FWP_VALUE0 *new_value)
{
    return FwpmEngineSetOption0(engine_handle, option, new_value);
}

/* Transactions */

DWORD WINAPI FwpmTransactionBegin0(HANDLE engine_handle, UINT32 flags)
{
    struct fwp_engine *eng;

    TRACE("(%p, 0x%x)\n", engine_handle, flags);

    if (flags & ~FWPM_TXN_READ_ONLY)
        return FWP_E_INVALID_FLAGS;

    EnterCriticalSection(&fwp_cs);
    eng = engine_lookup_locked(engine_handle);
    if (!eng)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    if (eng->in_txn)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_TXN_IN_PROGRESS;
    }
    eng->in_txn = TRUE;
    eng->txn_flags = flags;
    LeaveCriticalSection(&fwp_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmTransactionCommit0(HANDLE engine_handle)
{
    struct fwp_engine *eng;

    TRACE("(%p)\n", engine_handle);

    EnterCriticalSection(&fwp_cs);
    eng = engine_lookup_locked(engine_handle);
    if (!eng)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    if (!eng->in_txn)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_NO_TXN_IN_PROGRESS;
    }
    eng->in_txn = FALSE;
    eng->txn_flags = 0;
    LeaveCriticalSection(&fwp_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmTransactionAbort0(HANDLE engine_handle)
{
    struct fwp_engine *eng;

    TRACE("(%p)\n", engine_handle);

    EnterCriticalSection(&fwp_cs);
    eng = engine_lookup_locked(engine_handle);
    if (!eng)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    if (!eng->in_txn)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_NO_TXN_IN_PROGRESS;
    }
    eng->in_txn = FALSE;
    eng->txn_flags = 0;
    LeaveCriticalSection(&fwp_cs);
    return ERROR_SUCCESS;
}

/* AppId helper */

DWORD WINAPI FwpmGetAppIdFromFileName0(const wchar_t *file_name, FWP_BYTE_BLOB **app_id)
{
    SIZE_T byte_len;
    FWP_BYTE_BLOB *blob;

    TRACE("(%s, %p)\n", debugstr_w(file_name), app_id);

    if (!file_name || !app_id)
        return FWP_E_NULL_POINTER;

    *app_id = NULL;
    byte_len = (wcslen(file_name) + 1) * sizeof(WCHAR);

    blob = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*blob) + byte_len);
    if (!blob)
        return FWP_E_OUT_OF_MEMORY;

    blob->size = (UINT32)byte_len;
    blob->data = (UINT8 *)(blob + 1);
    memcpy(blob->data, file_name, byte_len);
    *app_id = blob;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmGetSidFromOnlineId0(const wchar_t *online_id, void **sid)
{
    TRACE("(%s, %p)\n", debugstr_w(online_id), sid);
    if (!online_id || !sid)
        return FWP_E_NULL_POINTER;
    *sid = NULL;
    return ERROR_NOT_SUPPORTED;
}

/* Providers */

DWORD WINAPI FwpmProviderAdd0(HANDLE engine_handle, const FWPM_PROVIDER0 *provider, PSECURITY_DESCRIPTOR sd)
{
    struct fwp_engine *eng;
    unsigned int i;
    int free_idx = -1;

    TRACE("(%p, %p, %p)\n", engine_handle, provider, sd);

    if (!provider)
        return FWP_E_NULL_POINTER;

    EnterCriticalSection(&fwp_cs);
    eng = engine_lookup_locked(engine_handle);
    if (!eng)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }

    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (providers[i].in_use)
        {
            if (!is_zero_guid(&provider->providerKey) &&
                !memcmp(&providers[i].data.providerKey, &provider->providerKey, sizeof(GUID)))
            {
                LeaveCriticalSection(&fwp_cs);
                return FWP_E_ALREADY_EXISTS;
            }
        }
        else if (free_idx < 0)
        {
            free_idx = (int)i;
        }
    }

    if (free_idx < 0)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_OUT_OF_MEMORY;
    }

    providers[free_idx].in_use = TRUE;
    providers[free_idx].owner_session = engine_handle;
    providers[free_idx].dynamic = (eng->flags & FWPM_SESSION_FLAG_DYNAMIC) != 0;
    providers[free_idx].data = *provider;
    providers[free_idx].data.displayData.name = NULL;
    providers[free_idx].data.displayData.description = NULL;
    providers[free_idx].data.providerData.size = 0;
    providers[free_idx].data.providerData.data = NULL;
    providers[free_idx].data.serviceName = NULL;
    LeaveCriticalSection(&fwp_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmProviderDeleteByKey0(HANDLE engine_handle, const GUID *key)
{
    unsigned int i;

    TRACE("(%p, %s)\n", engine_handle, wine_dbgstr_guid(key));

    if (!key)
        return FWP_E_NULL_POINTER;

    EnterCriticalSection(&fwp_cs);
    if (!engine_lookup_locked(engine_handle))
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (providers[i].in_use && !memcmp(&providers[i].data.providerKey, key, sizeof(GUID)))
        {
            providers[i].in_use = FALSE;
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_PROVIDER_NOT_FOUND;
}

DWORD WINAPI FwpmProviderGetByKey0(HANDLE engine_handle, const GUID *key, FWPM_PROVIDER0 **provider)
{
    unsigned int i;
    FWPM_PROVIDER0 *out;

    TRACE("(%p, %s, %p)\n", engine_handle, wine_dbgstr_guid(key), provider);

    if (!key || !provider)
        return FWP_E_NULL_POINTER;
    *provider = NULL;

    EnterCriticalSection(&fwp_cs);
    if (!engine_lookup_locked(engine_handle))
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (providers[i].in_use && !memcmp(&providers[i].data.providerKey, key, sizeof(GUID)))
        {
            out = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*out));
            if (!out)
            {
                LeaveCriticalSection(&fwp_cs);
                return FWP_E_OUT_OF_MEMORY;
            }
            *out = providers[i].data;
            *provider = out;
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_PROVIDER_NOT_FOUND;
}

/* SubLayers */

DWORD WINAPI FwpmSubLayerAdd0(HANDLE engine_handle, const FWPM_SUBLAYER0 *sublayer, PSECURITY_DESCRIPTOR sd)
{
    struct fwp_engine *eng;
    unsigned int i;
    int free_idx = -1;

    TRACE("(%p, %p, %p)\n", engine_handle, sublayer, sd);

    if (!sublayer)
        return FWP_E_NULL_POINTER;

    EnterCriticalSection(&fwp_cs);
    eng = engine_lookup_locked(engine_handle);
    if (!eng)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }

    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (sublayers[i].in_use)
        {
            if (!is_zero_guid(&sublayer->subLayerKey) &&
                !memcmp(&sublayers[i].data.subLayerKey, &sublayer->subLayerKey, sizeof(GUID)))
            {
                LeaveCriticalSection(&fwp_cs);
                return FWP_E_ALREADY_EXISTS;
            }
        }
        else if (free_idx < 0)
        {
            free_idx = (int)i;
        }
    }

    if (free_idx < 0)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_TOO_MANY_SUBLAYERS;
    }

    sublayers[free_idx].in_use = TRUE;
    sublayers[free_idx].owner_session = engine_handle;
    sublayers[free_idx].dynamic = (eng->flags & FWPM_SESSION_FLAG_DYNAMIC) != 0;
    sublayers[free_idx].data = *sublayer;
    sublayers[free_idx].data.displayData.name = NULL;
    sublayers[free_idx].data.displayData.description = NULL;
    sublayers[free_idx].data.providerKey = NULL;
    sublayers[free_idx].data.providerData.size = 0;
    sublayers[free_idx].data.providerData.data = NULL;
    LeaveCriticalSection(&fwp_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmSubLayerDeleteByKey0(HANDLE engine_handle, const GUID *key)
{
    unsigned int i;

    TRACE("(%p, %s)\n", engine_handle, wine_dbgstr_guid(key));

    if (!key)
        return FWP_E_NULL_POINTER;

    EnterCriticalSection(&fwp_cs);
    if (!engine_lookup_locked(engine_handle))
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (sublayers[i].in_use && !memcmp(&sublayers[i].data.subLayerKey, key, sizeof(GUID)))
        {
            sublayers[i].in_use = FALSE;
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_SUBLAYER_NOT_FOUND;
}

DWORD WINAPI FwpmSubLayerGetByKey0(HANDLE engine_handle, const GUID *key, FWPM_SUBLAYER0 **sublayer)
{
    unsigned int i;
    FWPM_SUBLAYER0 *out;

    TRACE("(%p, %s, %p)\n", engine_handle, wine_dbgstr_guid(key), sublayer);

    if (!key || !sublayer)
        return FWP_E_NULL_POINTER;
    *sublayer = NULL;

    EnterCriticalSection(&fwp_cs);
    if (!engine_lookup_locked(engine_handle))
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (sublayers[i].in_use && !memcmp(&sublayers[i].data.subLayerKey, key, sizeof(GUID)))
        {
            out = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*out));
            if (!out)
            {
                LeaveCriticalSection(&fwp_cs);
                return FWP_E_OUT_OF_MEMORY;
            }
            *out = sublayers[i].data;
            *sublayer = out;
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_SUBLAYER_NOT_FOUND;
}

/* Callouts */

DWORD WINAPI FwpmCalloutAdd0(HANDLE engine_handle, const FWPM_CALLOUT0 *callout,
                             PSECURITY_DESCRIPTOR sd, UINT32 *id)
{
    struct fwp_engine *eng;
    unsigned int i;
    int free_idx = -1;
    UINT32 assigned_id;

    TRACE("(%p, %p, %p, %p)\n", engine_handle, callout, sd, id);

    if (!callout)
        return FWP_E_NULL_POINTER;

    EnterCriticalSection(&fwp_cs);
    eng = engine_lookup_locked(engine_handle);
    if (!eng)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }

    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (callouts[i].in_use)
        {
            if (!is_zero_guid(&callout->calloutKey) &&
                !memcmp(&callouts[i].data.calloutKey, &callout->calloutKey, sizeof(GUID)))
            {
                LeaveCriticalSection(&fwp_cs);
                return FWP_E_ALREADY_EXISTS;
            }
        }
        else if (free_idx < 0)
        {
            free_idx = (int)i;
        }
    }

    if (free_idx < 0)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_OUT_OF_MEMORY;
    }

    assigned_id = callout->calloutId ? callout->calloutId : next_callout_id++;
    callouts[free_idx].in_use = TRUE;
    callouts[free_idx].owner_session = engine_handle;
    callouts[free_idx].dynamic = (eng->flags & FWPM_SESSION_FLAG_DYNAMIC) != 0;
    callouts[free_idx].data = *callout;
    callouts[free_idx].data.calloutId = assigned_id;
    callouts[free_idx].data.displayData.name = NULL;
    callouts[free_idx].data.displayData.description = NULL;
    callouts[free_idx].data.providerKey = NULL;
    callouts[free_idx].data.providerData.size = 0;
    callouts[free_idx].data.providerData.data = NULL;
    if (is_zero_guid(&callouts[free_idx].data.calloutKey))
        make_synthetic_guid(&callouts[free_idx].data.calloutKey, assigned_id);
    if (id)
        *id = assigned_id;
    LeaveCriticalSection(&fwp_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmCalloutDeleteById0(HANDLE engine_handle, UINT32 id)
{
    unsigned int i;

    TRACE("(%p, %u)\n", engine_handle, id);

    EnterCriticalSection(&fwp_cs);
    if (!engine_lookup_locked(engine_handle))
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (callouts[i].in_use && callouts[i].data.calloutId == id)
        {
            callouts[i].in_use = FALSE;
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_CALLOUT_NOT_FOUND;
}

DWORD WINAPI FwpmCalloutDeleteByKey0(HANDLE engine_handle, const GUID *key)
{
    unsigned int i;

    TRACE("(%p, %s)\n", engine_handle, wine_dbgstr_guid(key));

    if (!key)
        return FWP_E_NULL_POINTER;

    EnterCriticalSection(&fwp_cs);
    if (!engine_lookup_locked(engine_handle))
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (callouts[i].in_use && !memcmp(&callouts[i].data.calloutKey, key, sizeof(GUID)))
        {
            callouts[i].in_use = FALSE;
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_CALLOUT_NOT_FOUND;
}

DWORD WINAPI FwpmCalloutGetById0(HANDLE engine_handle, UINT32 id, FWPM_CALLOUT0 **callout)
{
    unsigned int i;
    FWPM_CALLOUT0 *out;

    TRACE("(%p, %u, %p)\n", engine_handle, id, callout);

    if (!callout)
        return FWP_E_NULL_POINTER;
    *callout = NULL;

    EnterCriticalSection(&fwp_cs);
    if (!engine_lookup_locked(engine_handle))
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (callouts[i].in_use && callouts[i].data.calloutId == id)
        {
            out = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*out));
            if (!out)
            {
                LeaveCriticalSection(&fwp_cs);
                return FWP_E_OUT_OF_MEMORY;
            }
            *out = callouts[i].data;
            *callout = out;
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_CALLOUT_NOT_FOUND;
}

DWORD WINAPI FwpmCalloutGetByKey0(HANDLE engine_handle, const GUID *key, FWPM_CALLOUT0 **callout)
{
    unsigned int i;
    FWPM_CALLOUT0 *out;

    TRACE("(%p, %s, %p)\n", engine_handle, wine_dbgstr_guid(key), callout);

    if (!key || !callout)
        return FWP_E_NULL_POINTER;
    *callout = NULL;

    EnterCriticalSection(&fwp_cs);
    if (!engine_lookup_locked(engine_handle))
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (callouts[i].in_use && !memcmp(&callouts[i].data.calloutKey, key, sizeof(GUID)))
        {
            out = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*out));
            if (!out)
            {
                LeaveCriticalSection(&fwp_cs);
                return FWP_E_OUT_OF_MEMORY;
            }
            *out = callouts[i].data;
            *callout = out;
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_CALLOUT_NOT_FOUND;
}

/* Filters */

DWORD WINAPI FwpmFilterAdd0(HANDLE engine_handle, const FWPM_FILTER0 *filter,
                            PSECURITY_DESCRIPTOR sd, UINT64 *id)
{
    struct fwp_engine *eng;
    unsigned int i;
    int free_idx = -1;
    UINT64 assigned_id;

    TRACE("(%p, %p, %p, %p)\n", engine_handle, filter, sd, id);

    if (!filter)
        return FWP_E_NULL_POINTER;

    EnterCriticalSection(&fwp_cs);
    eng = engine_lookup_locked(engine_handle);
    if (!eng)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }

    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (filters[i].in_use)
        {
            if (!is_zero_guid(&filter->filterKey) &&
                !memcmp(&filters[i].data.filterKey, &filter->filterKey, sizeof(GUID)))
            {
                LeaveCriticalSection(&fwp_cs);
                return FWP_E_ALREADY_EXISTS;
            }
        }
        else if (free_idx < 0)
        {
            free_idx = (int)i;
        }
    }

    if (free_idx < 0)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_OUT_OF_MEMORY;
    }

    assigned_id = next_filter_id++;
    filters[free_idx].in_use = TRUE;
    filters[free_idx].owner_session = engine_handle;
    filters[free_idx].dynamic = (eng->flags & FWPM_SESSION_FLAG_DYNAMIC) != 0;
    filters[free_idx].data = *filter;
    filters[free_idx].data.filterId = assigned_id;
    filters[free_idx].data.displayData.name = NULL;
    filters[free_idx].data.displayData.description = NULL;
    filters[free_idx].data.providerKey = NULL;
    filters[free_idx].data.providerData.size = 0;
    filters[free_idx].data.providerData.data = NULL;
    filters[free_idx].data.filterCondition = NULL;
    filters[free_idx].data.numFilterConditions = 0;
    filters[free_idx].data.reserved = NULL;
    if (is_zero_guid(&filters[free_idx].data.filterKey))
        make_synthetic_guid(&filters[free_idx].data.filterKey, assigned_id);
    if (id)
        *id = assigned_id;
    LeaveCriticalSection(&fwp_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmFilterDeleteById0(HANDLE engine_handle, UINT64 id)
{
    unsigned int i;

    TRACE("(%p, %s)\n", engine_handle, wine_dbgstr_longlong(id));

    EnterCriticalSection(&fwp_cs);
    if (!engine_lookup_locked(engine_handle))
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (filters[i].in_use && filters[i].data.filterId == id)
        {
            filters[i].in_use = FALSE;
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_FILTER_NOT_FOUND;
}

DWORD WINAPI FwpmFilterDeleteByKey0(HANDLE engine_handle, const GUID *key)
{
    unsigned int i;

    TRACE("(%p, %s)\n", engine_handle, wine_dbgstr_guid(key));

    if (!key)
        return FWP_E_NULL_POINTER;

    EnterCriticalSection(&fwp_cs);
    if (!engine_lookup_locked(engine_handle))
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (filters[i].in_use && !memcmp(&filters[i].data.filterKey, key, sizeof(GUID)))
        {
            filters[i].in_use = FALSE;
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_FILTER_NOT_FOUND;
}

DWORD WINAPI FwpmFilterGetById0(HANDLE engine_handle, UINT64 id, FWPM_FILTER0 **filter)
{
    unsigned int i;
    FWPM_FILTER0 *out;

    TRACE("(%p, %s, %p)\n", engine_handle, wine_dbgstr_longlong(id), filter);

    if (!filter)
        return FWP_E_NULL_POINTER;
    *filter = NULL;

    EnterCriticalSection(&fwp_cs);
    if (!engine_lookup_locked(engine_handle))
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (filters[i].in_use && filters[i].data.filterId == id)
        {
            out = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*out));
            if (!out)
            {
                LeaveCriticalSection(&fwp_cs);
                return FWP_E_OUT_OF_MEMORY;
            }
            *out = filters[i].data;
            *filter = out;
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_FILTER_NOT_FOUND;
}

DWORD WINAPI FwpmFilterGetByKey0(HANDLE engine_handle, const GUID *key, FWPM_FILTER0 **filter)
{
    unsigned int i;
    FWPM_FILTER0 *out;

    TRACE("(%p, %s, %p)\n", engine_handle, wine_dbgstr_guid(key), filter);

    if (!key || !filter)
        return FWP_E_NULL_POINTER;
    *filter = NULL;

    EnterCriticalSection(&fwp_cs);
    if (!engine_lookup_locked(engine_handle))
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (filters[i].in_use && !memcmp(&filters[i].data.filterKey, key, sizeof(GUID)))
        {
            out = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*out));
            if (!out)
            {
                LeaveCriticalSection(&fwp_cs);
                return FWP_E_OUT_OF_MEMORY;
            }
            *out = filters[i].data;
            *filter = out;
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_FILTER_NOT_FOUND;
}

/* Provider contexts */

static DWORD pctx_add_common(HANDLE engine_handle, const void *pctx, PSECURITY_DESCRIPTOR sd, UINT64 *id)
{
    struct fwp_engine *eng;
    const GUID *key = (const GUID *)pctx;
    unsigned int i;
    int free_idx = -1;
    UINT64 assigned_id;

    if (!pctx)
        return FWP_E_NULL_POINTER;

    EnterCriticalSection(&fwp_cs);
    eng = engine_lookup_locked(engine_handle);
    if (!eng)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (pcontexts[i].in_use)
        {
            if (!is_zero_guid(key) && !memcmp(&pcontexts[i].key, key, sizeof(GUID)))
            {
                LeaveCriticalSection(&fwp_cs);
                return FWP_E_ALREADY_EXISTS;
            }
        }
        else if (free_idx < 0)
            free_idx = (int)i;
    }
    if (free_idx < 0)
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_OUT_OF_MEMORY;
    }
    assigned_id = next_pctx_id++;
    pcontexts[free_idx].in_use = TRUE;
    pcontexts[free_idx].owner_session = engine_handle;
    pcontexts[free_idx].dynamic = (eng->flags & FWPM_SESSION_FLAG_DYNAMIC) != 0;
    pcontexts[free_idx].key = *key;
    pcontexts[free_idx].id = assigned_id;
    if (id)
        *id = assigned_id;
    LeaveCriticalSection(&fwp_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmProviderContextAdd0(HANDLE engine, const void *pctx, PSECURITY_DESCRIPTOR sd, UINT64 *id)
{
    return pctx_add_common(engine, pctx, sd, id);
}

DWORD WINAPI FwpmProviderContextAdd1(HANDLE engine, const void *pctx, PSECURITY_DESCRIPTOR sd, UINT64 *id)
{
    return pctx_add_common(engine, pctx, sd, id);
}

DWORD WINAPI FwpmProviderContextAdd2(HANDLE engine, const void *pctx, PSECURITY_DESCRIPTOR sd, UINT64 *id)
{
    return pctx_add_common(engine, pctx, sd, id);
}

DWORD WINAPI FwpmProviderContextAdd3(HANDLE engine, const void *pctx, PSECURITY_DESCRIPTOR sd, UINT64 *id)
{
    return pctx_add_common(engine, pctx, sd, id);
}

DWORD WINAPI FwpmProviderContextDeleteById0(HANDLE engine, UINT64 id)
{
    unsigned int i;

    EnterCriticalSection(&fwp_cs);
    if (!engine_lookup_locked(engine))
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (pcontexts[i].in_use && pcontexts[i].id == id)
        {
            pcontexts[i].in_use = FALSE;
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_PROVIDER_CONTEXT_NOT_FOUND;
}

DWORD WINAPI FwpmProviderContextDeleteByKey0(HANDLE engine, const GUID *key)
{
    unsigned int i;

    if (!key)
        return FWP_E_NULL_POINTER;

    EnterCriticalSection(&fwp_cs);
    if (!engine_lookup_locked(engine))
    {
        LeaveCriticalSection(&fwp_cs);
        return FWP_E_INVALID_HANDLE;
    }
    for (i = 0; i < MAX_OBJECTS; i++)
    {
        if (pcontexts[i].in_use && !memcmp(&pcontexts[i].key, key, sizeof(GUID)))
        {
            pcontexts[i].in_use = FALSE;
            LeaveCriticalSection(&fwp_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&fwp_cs);
    return FWP_E_PROVIDER_CONTEXT_NOT_FOUND;
}

static DWORD pctx_get_by_id_common(HANDLE engine, UINT64 id, void **out)
{
    if (!out)
        return FWP_E_NULL_POINTER;
    *out = NULL;
    if (!fwp_engine_is_valid(engine))
        return FWP_E_INVALID_HANDLE;
    return FWP_E_PROVIDER_CONTEXT_NOT_FOUND;
}

static DWORD pctx_get_by_key_common(HANDLE engine, const GUID *key, void **out)
{
    if (!key || !out)
        return FWP_E_NULL_POINTER;
    *out = NULL;
    if (!fwp_engine_is_valid(engine))
        return FWP_E_INVALID_HANDLE;
    return FWP_E_PROVIDER_CONTEXT_NOT_FOUND;
}

DWORD WINAPI FwpmProviderContextGetById0(HANDLE engine, UINT64 id, void **out) { return pctx_get_by_id_common(engine, id, out); }
DWORD WINAPI FwpmProviderContextGetById1(HANDLE engine, UINT64 id, void **out) { return pctx_get_by_id_common(engine, id, out); }
DWORD WINAPI FwpmProviderContextGetById2(HANDLE engine, UINT64 id, void **out) { return pctx_get_by_id_common(engine, id, out); }
DWORD WINAPI FwpmProviderContextGetById3(HANDLE engine, UINT64 id, void **out) { return pctx_get_by_id_common(engine, id, out); }
DWORD WINAPI FwpmProviderContextGetByKey0(HANDLE engine, const GUID *key, void **out) { return pctx_get_by_key_common(engine, key, out); }
DWORD WINAPI FwpmProviderContextGetByKey1(HANDLE engine, const GUID *key, void **out) { return pctx_get_by_key_common(engine, key, out); }
DWORD WINAPI FwpmProviderContextGetByKey2(HANDLE engine, const GUID *key, void **out) { return pctx_get_by_key_common(engine, key, out); }
DWORD WINAPI FwpmProviderContextGetByKey3(HANDLE engine, const GUID *key, void **out) { return pctx_get_by_key_common(engine, key, out); }

/* Generic enumerator, subscription, and security-info helpers */

static DWORD fwp_enum_create(HANDLE engine, const void *tmpl, HANDLE *enum_handle)
{
    HANDLE h;

    if (!enum_handle)
        return FWP_E_NULL_POINTER;
    *enum_handle = NULL;
    if (!fwp_engine_is_valid(engine))
        return FWP_E_INVALID_HANDLE;
    h = fwp_alloc_handle(FWP_HANDLE_ENUM, engine);
    if (!h)
        return FWP_E_OUT_OF_MEMORY;
    *enum_handle = h;
    return ERROR_SUCCESS;
}

static DWORD fwp_enum_destroy(HANDLE engine, HANDLE enum_handle)
{
    if (!fwp_engine_is_valid(engine))
        return FWP_E_INVALID_HANDLE;
    if (!fwp_free_handle(FWP_HANDLE_ENUM, enum_handle))
        return FWP_E_INVALID_ENUMERATOR;
    return ERROR_SUCCESS;
}

static DWORD fwp_enum_next_empty(HANDLE engine, HANDLE enum_handle, UINT32 requested, void ***entries, UINT32 *returned)
{
    if (!entries || !returned)
        return FWP_E_NULL_POINTER;
    *entries = NULL;
    *returned = 0;
    if (!fwp_engine_is_valid(engine))
        return FWP_E_INVALID_HANDLE;
    if (!fwp_handle_is_valid(FWP_HANDLE_ENUM, enum_handle))
        return FWP_E_INVALID_ENUMERATOR;
    return ERROR_SUCCESS;
}

static DWORD fwp_subscribe_common(HANDLE engine, const void *sub, void *callback, void *context, HANDLE *change_handle)
{
    HANDLE h;

    if (!sub || !callback || !change_handle)
        return FWP_E_NULL_POINTER;
    *change_handle = NULL;
    if (!fwp_engine_is_valid(engine))
        return FWP_E_INVALID_HANDLE;
    h = fwp_alloc_handle(FWP_HANDLE_SUB, engine);
    if (!h)
        return FWP_E_OUT_OF_MEMORY;
    *change_handle = h;
    return ERROR_SUCCESS;
}

static DWORD fwp_unsubscribe_common(HANDLE engine, HANDLE change_handle)
{
    if (!fwp_engine_is_valid(engine))
        return FWP_E_INVALID_HANDLE;
    if (!fwp_free_handle(FWP_HANDLE_SUB, change_handle))
        return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

static DWORD fwp_subscriptions_get_empty(HANDLE engine, void ***entries, UINT32 *num)
{
    if (!entries || !num)
        return FWP_E_NULL_POINTER;
    *entries = NULL;
    *num = 0;
    if (!fwp_engine_is_valid(engine))
        return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

static DWORD fwp_get_sec_info_key(HANDLE engine, const GUID *key, SECURITY_INFORMATION sec_info,
                                  PSID *sid_owner, PSID *sid_group, PACL *dacl, PACL *sacl,
                                  PSECURITY_DESCRIPTOR *sd)
{
    if (!key)
        return FWP_E_NULL_POINTER;
    if (!fwp_engine_is_valid(engine))
        return FWP_E_INVALID_HANDLE;
    if (sid_owner) *sid_owner = NULL;
    if (sid_group) *sid_group = NULL;
    if (dacl) *dacl = NULL;
    if (sacl) *sacl = NULL;
    if (sd) *sd = NULL;
    return ERROR_SUCCESS;
}

static DWORD fwp_set_sec_info_key(HANDLE engine, const GUID *key, SECURITY_INFORMATION sec_info,
                                  const SID *sid_owner, const SID *sid_group, const ACL *dacl, const ACL *sacl)
{
    if (!key)
        return FWP_E_NULL_POINTER;
    if (!fwp_engine_is_valid(engine))
        return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

static DWORD fwp_get_sec_info_global(HANDLE engine, SECURITY_INFORMATION sec_info,
                                     PSID *sid_owner, PSID *sid_group, PACL *dacl, PACL *sacl,
                                     PSECURITY_DESCRIPTOR *sd)
{
    if (!fwp_engine_is_valid(engine))
        return FWP_E_INVALID_HANDLE;
    if (sid_owner) *sid_owner = NULL;
    if (sid_group) *sid_group = NULL;
    if (dacl) *dacl = NULL;
    if (sacl) *sacl = NULL;
    if (sd) *sd = NULL;
    return ERROR_SUCCESS;
}

static DWORD fwp_set_sec_info_global(HANDLE engine, SECURITY_INFORMATION sec_info,
                                     const SID *sid_owner, const SID *sid_group, const ACL *dacl, const ACL *sacl)
{
    if (!fwp_engine_is_valid(engine))
        return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

/* Filter enum / sub / sec */
DWORD WINAPI FwpmFilterCreateEnumHandle0(HANDLE engine, const void *tmpl, HANDLE *eh) { return fwp_enum_create(engine, tmpl, eh); }
DWORD WINAPI FwpmFilterCreatePreciseEnumHandle(HANDLE engine, const void *tmpl, HANDLE *eh) { return fwp_enum_create(engine, tmpl, eh); }
DWORD WINAPI FwpmFilterDestroyEnumHandle0(HANDLE engine, HANDLE eh) { return fwp_enum_destroy(engine, eh); }
DWORD WINAPI FwpmFilterEnum0(HANDLE engine, HANDLE eh, UINT32 req, FWPM_FILTER0 ***entries, UINT32 *ret)
{
    return fwp_enum_next_empty(engine, eh, req, (void ***)entries, ret);
}
DWORD WINAPI FwpmFilterSubscribeChanges0(HANDLE e, const void *s, void *cb, void *ctx, HANDLE *h) { return fwp_subscribe_common(e, s, cb, ctx, h); }
DWORD WINAPI FwpmFilterUnsubscribeChanges0(HANDLE e, HANDLE h) { return fwp_unsubscribe_common(e, h); }
DWORD WINAPI FwpmFilterSubscriptionsGet0(HANDLE e, void ***ent, UINT32 *n) { return fwp_subscriptions_get_empty(e, ent, n); }
DWORD WINAPI FwpmFilterGetSecurityInfoByKey0(HANDLE e, const GUID *k, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd) { return fwp_get_sec_info_key(e, k, si, o, g, d, s, sd); }
DWORD WINAPI FwpmFilterSetSecurityInfoByKey0(HANDLE e, const GUID *k, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s) { return fwp_set_sec_info_key(e, k, si, o, g, d, s); }

/* Callout enum / sub / sec */
DWORD WINAPI FwpmCalloutCreateEnumHandle0(HANDLE e, const void *t, HANDLE *eh) { return fwp_enum_create(e, t, eh); }
DWORD WINAPI FwpmCalloutDestroyEnumHandle0(HANDLE e, HANDLE eh) { return fwp_enum_destroy(e, eh); }
DWORD WINAPI FwpmCalloutEnum0(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmCalloutSubscribeChanges0(HANDLE e, const void *s, void *cb, void *ctx, HANDLE *h) { return fwp_subscribe_common(e, s, cb, ctx, h); }
DWORD WINAPI FwpmCalloutUnsubscribeChanges0(HANDLE e, HANDLE h) { return fwp_unsubscribe_common(e, h); }
DWORD WINAPI FwpmCalloutSubscriptionsGet0(HANDLE e, void ***ent, UINT32 *n) { return fwp_subscriptions_get_empty(e, ent, n); }
DWORD WINAPI FwpmCalloutGetSecurityInfoByKey0(HANDLE e, const GUID *k, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd) { return fwp_get_sec_info_key(e, k, si, o, g, d, s, sd); }
DWORD WINAPI FwpmCalloutSetSecurityInfoByKey0(HANDLE e, const GUID *k, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s) { return fwp_set_sec_info_key(e, k, si, o, g, d, s); }

/* Provider enum / sub / sec */
DWORD WINAPI FwpmProviderCreateEnumHandle0(HANDLE e, const void *t, HANDLE *eh) { return fwp_enum_create(e, t, eh); }
DWORD WINAPI FwpmProviderDestroyEnumHandle0(HANDLE e, HANDLE eh) { return fwp_enum_destroy(e, eh); }
DWORD WINAPI FwpmProviderEnum0(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmProviderSubscribeChanges0(HANDLE e, const void *s, void *cb, void *ctx, HANDLE *h) { return fwp_subscribe_common(e, s, cb, ctx, h); }
DWORD WINAPI FwpmProviderUnsubscribeChanges0(HANDLE e, HANDLE h) { return fwp_unsubscribe_common(e, h); }
DWORD WINAPI FwpmProviderSubscriptionsGet0(HANDLE e, void ***ent, UINT32 *n) { return fwp_subscriptions_get_empty(e, ent, n); }
DWORD WINAPI FwpmProviderGetSecurityInfoByKey0(HANDLE e, const GUID *k, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd) { return fwp_get_sec_info_key(e, k, si, o, g, d, s, sd); }
DWORD WINAPI FwpmProviderSetSecurityInfoByKey0(HANDLE e, const GUID *k, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s) { return fwp_set_sec_info_key(e, k, si, o, g, d, s); }

/* ProviderContext enum / sub / sec */
DWORD WINAPI FwpmProviderContextCreateEnumHandle0(HANDLE e, const void *t, HANDLE *eh) { return fwp_enum_create(e, t, eh); }
DWORD WINAPI FwpmProviderContextDestroyEnumHandle0(HANDLE e, HANDLE eh) { return fwp_enum_destroy(e, eh); }
DWORD WINAPI FwpmProviderContextEnum0(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmProviderContextEnum1(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmProviderContextEnum2(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmProviderContextEnum3(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmProviderContextSubscribeChanges0(HANDLE e, const void *s, void *cb, void *ctx, HANDLE *h) { return fwp_subscribe_common(e, s, cb, ctx, h); }
DWORD WINAPI FwpmProviderContextUnsubscribeChanges0(HANDLE e, HANDLE h) { return fwp_unsubscribe_common(e, h); }
DWORD WINAPI FwpmProviderContextSubscriptionsGet0(HANDLE e, void ***ent, UINT32 *n) { return fwp_subscriptions_get_empty(e, ent, n); }
DWORD WINAPI FwpmProviderContextGetSecurityInfoByKey0(HANDLE e, const GUID *k, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd) { return fwp_get_sec_info_key(e, k, si, o, g, d, s, sd); }
DWORD WINAPI FwpmProviderContextSetSecurityInfoByKey0(HANDLE e, const GUID *k, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s) { return fwp_set_sec_info_key(e, k, si, o, g, d, s); }

/* SubLayer enum / sub / sec */
DWORD WINAPI FwpmSubLayerCreateEnumHandle0(HANDLE e, const void *t, HANDLE *eh) { return fwp_enum_create(e, t, eh); }
DWORD WINAPI FwpmSubLayerDestroyEnumHandle0(HANDLE e, HANDLE eh) { return fwp_enum_destroy(e, eh); }
DWORD WINAPI FwpmSubLayerEnum0(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmSubLayerSubscribeChanges0(HANDLE e, const void *s, void *cb, void *ctx, HANDLE *h) { return fwp_subscribe_common(e, s, cb, ctx, h); }
DWORD WINAPI FwpmSubLayerUnsubscribeChanges0(HANDLE e, HANDLE h) { return fwp_unsubscribe_common(e, h); }
DWORD WINAPI FwpmSubLayerSubscriptionsGet0(HANDLE e, void ***ent, UINT32 *n) { return fwp_subscriptions_get_empty(e, ent, n); }
DWORD WINAPI FwpmSubLayerGetSecurityInfoByKey0(HANDLE e, const GUID *k, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd) { return fwp_get_sec_info_key(e, k, si, o, g, d, s, sd); }
DWORD WINAPI FwpmSubLayerSetSecurityInfoByKey0(HANDLE e, const GUID *k, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s) { return fwp_set_sec_info_key(e, k, si, o, g, d, s); }

/* Layer enum / get / sec */
DWORD WINAPI FwpmLayerCreateEnumHandle0(HANDLE e, const void *t, HANDLE *eh) { return fwp_enum_create(e, t, eh); }
DWORD WINAPI FwpmLayerDestroyEnumHandle0(HANDLE e, HANDLE eh) { return fwp_enum_destroy(e, eh); }
DWORD WINAPI FwpmLayerEnum0(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmLayerGetById0(HANDLE e, UINT16 id, void **layer)
{
    if (!layer) return FWP_E_NULL_POINTER;
    *layer = NULL;
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return FWP_E_LAYER_NOT_FOUND;
}
DWORD WINAPI FwpmLayerGetByKey0(HANDLE e, const GUID *k, void **layer)
{
    if (!k || !layer) return FWP_E_NULL_POINTER;
    *layer = NULL;
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return FWP_E_LAYER_NOT_FOUND;
}
DWORD WINAPI FwpmLayerGetSecurityInfoByKey0(HANDLE e, const GUID *k, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd) { return fwp_get_sec_info_key(e, k, si, o, g, d, s, sd); }
DWORD WINAPI FwpmLayerSetSecurityInfoByKey0(HANDLE e, const GUID *k, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s) { return fwp_set_sec_info_key(e, k, si, o, g, d, s); }

/* Session enum */
DWORD WINAPI FwpmSessionCreateEnumHandle0(HANDLE e, const void *t, HANDLE *eh) { return fwp_enum_create(e, t, eh); }
DWORD WINAPI FwpmSessionDestroyEnumHandle0(HANDLE e, HANDLE eh) { return fwp_enum_destroy(e, eh); }
DWORD WINAPI FwpmSessionEnum0(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }

/* Engine & global security info */
DWORD WINAPI FwpmEngineGetSecurityInfo0(HANDLE e, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd) { return fwp_get_sec_info_global(e, si, o, g, d, s, sd); }
DWORD WINAPI FwpmEngineSetSecurityInfo0(HANDLE e, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s) { return fwp_set_sec_info_global(e, si, o, g, d, s); }
DWORD WINAPI FwpmNetEventsGetSecurityInfo0(HANDLE e, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd) { return fwp_get_sec_info_global(e, si, o, g, d, s, sd); }
DWORD WINAPI FwpmNetEventsSetSecurityInfo0(HANDLE e, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s) { return fwp_set_sec_info_global(e, si, o, g, d, s); }
DWORD WINAPI FwpmConnectionGetSecurityInfo0(HANDLE e, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd) { return fwp_get_sec_info_global(e, si, o, g, d, s, sd); }
DWORD WINAPI FwpmConnectionSetSecurityInfo0(HANDLE e, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s) { return fwp_set_sec_info_global(e, si, o, g, d, s); }
DWORD WINAPI FwpmvSwitchEventsGetSecurityInfo0(HANDLE e, SECURITY_INFORMATION si, PSID *o, PSID *g, PACL *d, PACL *s, PSECURITY_DESCRIPTOR *sd) { return fwp_get_sec_info_global(e, si, o, g, d, s, sd); }
DWORD WINAPI FwpmvSwitchEventsSetSecurityInfo0(HANDLE e, SECURITY_INFORMATION si, const SID *o, const SID *g, const ACL *d, const ACL *s) { return fwp_set_sec_info_global(e, si, o, g, d, s); }

/* NetEvents */
DWORD WINAPI FwpmNetEventCreateEnumHandle0(HANDLE e, const void *t, HANDLE *eh) { return fwp_enum_create(e, t, eh); }
DWORD WINAPI FwpmNetEventCreateEnumHandleEx(HANDLE e, const void *t, UINT32 flags, HANDLE *eh) { return fwp_enum_create(e, t, eh); }
DWORD WINAPI FwpmNetEventDestroyEnumHandle0(HANDLE e, HANDLE eh) { return fwp_enum_destroy(e, eh); }
DWORD WINAPI FwpmNetEventEnum0(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmNetEventEnum1(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmNetEventEnum2(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmNetEventEnum3(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmNetEventEnum4(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmNetEventEnum5(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmNetEventSubscribe0(HANDLE e, const void *s, void *cb, void *ctx, HANDLE *h) { return fwp_subscribe_common(e, s, cb, ctx, h); }
DWORD WINAPI FwpmNetEventSubscribe1(HANDLE e, const void *s, void *cb, void *ctx, HANDLE *h) { return fwp_subscribe_common(e, s, cb, ctx, h); }
DWORD WINAPI FwpmNetEventSubscribe2(HANDLE e, const void *s, void *cb, void *ctx, HANDLE *h) { return fwp_subscribe_common(e, s, cb, ctx, h); }
DWORD WINAPI FwpmNetEventSubscribe3(HANDLE e, const void *s, void *cb, void *ctx, HANDLE *h) { return fwp_subscribe_common(e, s, cb, ctx, h); }
DWORD WINAPI FwpmNetEventSubscribe4(HANDLE e, const void *s, void *cb, void *ctx, HANDLE *h) { return fwp_subscribe_common(e, s, cb, ctx, h); }
DWORD WINAPI FwpmNetEventSubscriptionsGet0(HANDLE e, void ***ent, UINT32 *n) { return fwp_subscriptions_get_empty(e, ent, n); }
DWORD WINAPI FwpmNetEventUnsubscribe0(HANDLE e, HANDLE h) { return fwp_unsubscribe_common(e, h); }
DWORD WINAPI FwpmNetEventsLost0(HANDLE e, UINT32 *lost)
{
    if (!lost) return FWP_E_NULL_POINTER;
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    *lost = 0;
    return ERROR_SUCCESS;
}

/* Connections / SystemPorts / vSwitch / DynamicKeyword / EventProvider / Diagnostics */
DWORD WINAPI FwpmConnectionCreateEnumHandle0(HANDLE e, const void *t, HANDLE *eh) { return fwp_enum_create(e, t, eh); }
DWORD WINAPI FwpmConnectionDestroyEnumHandle0(HANDLE e, HANDLE eh) { return fwp_enum_destroy(e, eh); }
DWORD WINAPI FwpmConnectionEnum0(HANDLE e, HANDLE eh, UINT32 r, void ***ent, UINT32 *n) { return fwp_enum_next_empty(e, eh, r, ent, n); }
DWORD WINAPI FwpmConnectionGetById0(HANDLE e, UINT64 id, void **conn)
{
    if (!conn) return FWP_E_NULL_POINTER;
    *conn = NULL;
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return FWP_E_NOT_FOUND;
}
DWORD WINAPI FwpmConnectionPolicyAdd0(HANDLE e, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8)
{
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}
DWORD WINAPI FwpmConnectionPolicyDeleteByKey0(HANDLE e, const GUID *k)
{
    if (!k) return FWP_E_NULL_POINTER;
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return FWP_E_NOT_FOUND;
}
DWORD WINAPI FwpmConnectionSubscribe0(HANDLE e, const void *s, void *cb, void *ctx, HANDLE *h) { return fwp_subscribe_common(e, s, cb, ctx, h); }
DWORD WINAPI FwpmConnectionUnsubscribe0(HANDLE e, HANDLE h) { return fwp_unsubscribe_common(e, h); }

DWORD WINAPI FwpmSystemPortsGet0(HANDLE e, void **ports)
{
    if (!ports) return FWP_E_NULL_POINTER;
    *ports = NULL;
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return FWP_E_NOT_FOUND;
}
DWORD WINAPI FwpmSystemPortsSubscribe0(HANDLE e, const void *s, void *cb, void *ctx, HANDLE *h) { return fwp_subscribe_common(e, s, cb, ctx, h); }
DWORD WINAPI FwpmSystemPortsUnsubscribe0(HANDLE e, HANDLE h) { return fwp_unsubscribe_common(e, h); }

DWORD WINAPI FwpmvSwitchEventSubscribe0(HANDLE e, const void *s, void *cb, void *ctx, HANDLE *h) { return fwp_subscribe_common(e, s, cb, ctx, h); }
DWORD WINAPI FwpmvSwitchEventUnsubscribe0(HANDLE e, HANDLE h) { return fwp_unsubscribe_common(e, h); }

DWORD WINAPI FwpmDynamicKeywordSubscribe0(DWORD flags, void *cb, void *ctx, HANDLE *sub_handle)
{
    HANDLE h;

    if (!cb || !sub_handle)
        return FWP_E_NULL_POINTER;
    h = fwp_alloc_handle(FWP_HANDLE_SUB, NULL);
    if (!h)
        return FWP_E_OUT_OF_MEMORY;
    *sub_handle = h;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmDynamicKeywordUnsubscribe0(HANDLE sub_handle)
{
    if (!fwp_free_handle(FWP_HANDLE_SUB, sub_handle))
        return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmEventProviderCreate0(const GUID *provider_key, HANDLE *event_handle)
{
    HANDLE h;

    if (!provider_key || !event_handle)
        return FWP_E_NULL_POINTER;
    h = fwp_alloc_handle(FWP_HANDLE_EVT, NULL);
    if (!h)
        return FWP_E_OUT_OF_MEMORY;
    *event_handle = h;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmEventProviderDestroy0(HANDLE event_handle)
{
    if (!fwp_free_handle(FWP_HANDLE_EVT, event_handle))
        return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmEventProviderFireNetEvent0(HANDLE event_handle, DWORD event_type, const void *header, const void *event_data)
{
    if (!fwp_handle_is_valid(FWP_HANDLE_EVT, event_handle))
        return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmEventProviderFireNetEventEx0(HANDLE event_handle, DWORD event_type, const void *header, const void *event_data, DWORD flags)
{
    if (!fwp_handle_is_valid(FWP_HANDLE_EVT, event_handle))
        return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmEventProviderIsNetEventTypeEnabled0(HANDLE event_handle, DWORD event_type, BOOL *enabled)
{
    if (!enabled)
        return FWP_E_NULL_POINTER;
    if (!fwp_handle_is_valid(FWP_HANDLE_EVT, event_handle))
        return FWP_E_INVALID_HANDLE;
    *enabled = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmDiagnoseNetFailure0(HANDLE e, const void *in_params, void **out_result)
{
    if (!in_params || !out_result) return FWP_E_NULL_POINTER;
    *out_result = NULL;
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI FwpmProcessNameResolutionEvent0(HANDLE e, const void *a2, const void *a3, void *a4)
{
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI FwpmTraceRestoreDefaults0(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

/* IPsec Tunnel helpers on Fwpm */
DWORD WINAPI FwpmIPsecTunnelAdd0(HANDLE e, DWORD f, const void *a3, const void *a4, DWORD n, const void *c, PSECURITY_DESCRIPTOR sd)
{
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}
DWORD WINAPI FwpmIPsecTunnelAdd1(HANDLE e, DWORD f, const void *a3, const void *a4, DWORD n, const void *c, const GUID *k, PSECURITY_DESCRIPTOR sd)
{
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}
DWORD WINAPI FwpmIPsecTunnelAdd2(HANDLE e, DWORD f, const void *a3, const void *a4, DWORD n, const void *c, const GUID *k, PSECURITY_DESCRIPTOR sd)
{
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}
DWORD WINAPI FwpmIPsecTunnelAdd3(HANDLE e, DWORD f, const void *a3, const void *a4, DWORD n, const void *c, const GUID *k, PSECURITY_DESCRIPTOR sd)
{
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}
DWORD WINAPI FwpmIPsecTunnelDeleteByKey0(HANDLE e, const GUID *k)
{
    if (!k) return FWP_E_NULL_POINTER;
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return FWP_E_NOT_FOUND;
}
DWORD WINAPI FwpmIPsecTunnelAddConditions0(HANDLE e, const GUID *k, DWORD f, DWORD n, const void *c)
{
    if (!k) return FWP_E_NULL_POINTER;
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}
DWORD WINAPI FwpmIPsecS2STunnelAddConditions0(HANDLE e, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}
DWORD WINAPI FwpmIPsecS2STunnelRemoveConditions0(HANDLE e, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}
DWORD WINAPI FwpmIPsecS2STunnelAddInterfaceToCompartment0(HANDLE e, void *a2, void *a3)
{
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}
DWORD WINAPI FwpmIPsecS2STunnelGetInterfaceForCompartment0(HANDLE e, void *a2, void *a3)
{
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return FWP_E_NOT_FOUND;
}
DWORD WINAPI FwpmIPsecS2STunnelRemoveInterfaceFromCompartment0(HANDLE e, void *a2)
{
    if (!fwp_engine_is_valid(e)) return FWP_E_INVALID_HANDLE;
    return ERROR_SUCCESS;
}
