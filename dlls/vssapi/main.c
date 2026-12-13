/*
 * Volume Shadow Copy Service API (vssapi.dll)
 *
 * Copyright 2014 Hans Leidekker for CodeWeavers
 * Copyright 2026 Wine Contributors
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
#include "objbase.h"
#include "vss.h"
#include "vswriter.h"
#include "vsbackup.h"
#include "wine/asm.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(vssapi);

struct vss_writer_state
{
    VSS_ID writer_id;
    VSS_ID snapshot_set_id;
    VSS_APPLICATION_LEVEL level;
    VSS_BACKUP_TYPE backup_type;
    VSS_RESTORE_TYPE restore_type;
    LONG context;
    HRESULT failure_hr;
    BOOL subscribed;
};

struct CVssWriter
{
    void **vtable;
    struct vss_writer_state *wrapper;
};

struct CVssJetWriter
{
    void **vtable;
    struct vss_writer_state *wrapper;
};

static struct vss_writer_state *ensure_writer_state(struct vss_writer_state **slot)
{
    if (!*slot)
    {
        *slot = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(**slot));
        if (*slot)
            (*slot)->level = VSS_APP_FRONT_END;
    }
    return *slot;
}

static void free_writer_state(struct vss_writer_state **slot)
{
    if (*slot)
    {
        HeapFree(GetProcessHeap(), 0, *slot);
        *slot = NULL;
    }
}

/******************************************************************
 *  ??0CVssWriter@@QAE@XZ (VSSAPI.@)
 */
DEFINE_THISCALL_WRAPPER(VSSAPI_CVssWriter_default_ctor, 4)
struct CVssWriter * __thiscall VSSAPI_CVssWriter_default_ctor(struct CVssWriter *writer)
{
    TRACE("(%p)\n", writer);
    writer->vtable = NULL;
    writer->wrapper = NULL;
    return writer;
}

/******************************************************************
 *  ??1CVssWriter@@UAE@XZ (VSSAPI.@)
 */
DEFINE_THISCALL_WRAPPER(VSSAPI_CVssWriter_dtor, 4)
void __thiscall VSSAPI_CVssWriter_dtor(struct CVssWriter *writer)
{
    TRACE("(%p)\n", writer);
    if (writer)
        free_writer_state(&writer->wrapper);
}

/******************************************************************
 *  ??0CVssJetWriter@@QAE@XZ (VSSAPI.@)
 */
DEFINE_THISCALL_WRAPPER(VSSAPI_CVssJetWriter_default_ctor, 4)
struct CVssJetWriter * __thiscall VSSAPI_CVssJetWriter_default_ctor(struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    writer->vtable = NULL;
    writer->wrapper = NULL;
    return writer;
}

/******************************************************************
 *  ??1CVssJetWriter@@UAE@XZ (VSSAPI.@)
 */
DEFINE_THISCALL_WRAPPER(VSSAPI_CVssJetWriter_dtor, 4)
void __thiscall VSSAPI_CVssJetWriter_dtor(struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    if (writer)
        free_writer_state(&writer->wrapper);
}

/* CVssWriter methods (__stdcall on i386, standard ABI on win64) */

HRESULT WINAPI VSSAPI_CVssWriter_Initialize(struct CVssWriter *writer, VSS_ID id,
    LPCWSTR name, VSS_USAGE_TYPE usage_type, VSS_SOURCE_TYPE source_type,
    VSS_APPLICATION_LEVEL level, DWORD timeout, VSS_ALTERNATE_WRITER_STATE alt_writer_state,
    BOOLEAN throttle, LPCWSTR instance)
{
    struct vss_writer_state *state;

    FIXME("(%p, %s, %s, %u, %u, %u, %lu, %u, %u, %s)\n", writer, debugstr_guid(&id),
          debugstr_w(name), usage_type, source_type, level, timeout, alt_writer_state,
          throttle, debugstr_w(instance));
    if (!writer) return E_INVALIDARG;
    state = ensure_writer_state(&writer->wrapper);
    if (state)
    {
        state->writer_id = id;
        state->level = level;
    }
    return S_OK;
}

HRESULT WINAPI VSSAPI_CVssWriter_Subscribe(struct CVssWriter *writer, DWORD flags)
{
    struct vss_writer_state *state;
    FIXME("(%p, %#lx)\n", writer, flags);
    if (!writer) return E_INVALIDARG;
    state = ensure_writer_state(&writer->wrapper);
    if (state) state->subscribed = TRUE;
    return S_OK;
}

HRESULT WINAPI VSSAPI_CVssWriter_Unsubscribe(struct CVssWriter *writer)
{
    FIXME("(%p)\n", writer);
    if (!writer) return E_INVALIDARG;
    if (writer->wrapper) writer->wrapper->subscribed = FALSE;
    return S_OK;
}

HRESULT WINAPI VSSAPI_CVssWriter_InstallAlternateWriter(struct CVssWriter *writer,
    VSS_ID writer_id, VSS_ID persistent_writer_id)
{
    FIXME("(%p, %s, %s)\n", writer, debugstr_guid(&writer_id), debugstr_guid(&persistent_writer_id));
    if (!writer) return E_INVALIDARG;
    return S_OK;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_AreComponentsSelected(const struct CVssWriter *writer)
{
    TRACE("(%p)\n", writer);
    return FALSE;
}

VSS_BACKUP_TYPE WINAPI VSSAPI_CVssWriter_GetBackupType(const struct CVssWriter *writer)
{
    TRACE("(%p)\n", writer);
    if (writer && writer->wrapper) return writer->wrapper->backup_type;
    return VSS_BT_UNDEFINED;
}

LONG WINAPI VSSAPI_CVssWriter_GetContext(const struct CVssWriter *writer)
{
    TRACE("(%p)\n", writer);
    if (writer && writer->wrapper) return writer->wrapper->context;
    return 0;
}

VSS_APPLICATION_LEVEL WINAPI VSSAPI_CVssWriter_GetCurrentLevel(const struct CVssWriter *writer)
{
    TRACE("(%p)\n", writer);
    if (writer && writer->wrapper) return writer->wrapper->level;
    return VSS_APP_FRONT_END;
}

GUID * WINAPI VSSAPI_CVssWriter_GetCurrentSnapshotSetId(const struct CVssWriter *writer, GUID *ret)
{
    TRACE("(%p, %p)\n", writer, ret);
    if (ret)
    {
        if (writer && writer->wrapper)
            *ret = writer->wrapper->snapshot_set_id;
        else
            memset(ret, 0, sizeof(*ret));
    }
    return ret;
}

LPCWSTR * WINAPI VSSAPI_CVssWriter_GetCurrentVolumeArray(const struct CVssWriter *writer)
{
    TRACE("(%p)\n", writer);
    return NULL;
}

UINT WINAPI VSSAPI_CVssWriter_GetCurrentVolumeCount(const struct CVssWriter *writer)
{
    TRACE("(%p)\n", writer);
    return 0;
}

VSS_RESTORE_TYPE WINAPI VSSAPI_CVssWriter_GetRestoreType(const struct CVssWriter *writer)
{
    TRACE("(%p)\n", writer);
    if (writer && writer->wrapper) return writer->wrapper->restore_type;
    return VSS_RTYPE_UNDEFINED;
}

HRESULT WINAPI VSSAPI_CVssWriter_GetSnapshotDeviceName(const struct CVssWriter *writer,
    LPCWSTR original_volume, LPCWSTR *snapshot_device)
{
    FIXME("(%p, %s, %p)\n", writer, debugstr_w(original_volume), snapshot_device);
    if (!original_volume || !snapshot_device) return E_INVALIDARG;
    *snapshot_device = NULL;
    return E_NOTIMPL;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_IsBootableSystemStateBackedUp(const struct CVssWriter *writer)
{
    TRACE("(%p)\n", writer);
    return FALSE;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_IsPartialFileSupportEnabled(const struct CVssWriter *writer)
{
    TRACE("(%p)\n", writer);
    return FALSE;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_IsPathAffected(const struct CVssWriter *writer, LPCWSTR path)
{
    TRACE("(%p, %s)\n", writer, debugstr_w(path));
    return FALSE;
}

HRESULT WINAPI VSSAPI_CVssWriter_SetWriterFailure(struct CVssWriter *writer, HRESULT hr)
{
    TRACE("(%p, %#lx)\n", writer, hr);
    if (!writer) return E_INVALIDARG;
    if (writer->wrapper) writer->wrapper->failure_hr = hr;
    return S_OK;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_OnIdentify(struct CVssWriter *writer, void *metadata)
{
    TRACE("(%p, %p)\n", writer, metadata);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_OnPrepareBackup(struct CVssWriter *writer, void *components)
{
    TRACE("(%p, %p)\n", writer, components);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_OnBackupComplete(struct CVssWriter *writer, void *components)
{
    TRACE("(%p, %p)\n", writer, components);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_OnBackupShutdown(struct CVssWriter *writer, VSS_ID snapshot_set_id)
{
    TRACE("(%p, %s)\n", writer, debugstr_guid(&snapshot_set_id));
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_OnPreRestore(struct CVssWriter *writer, void *components)
{
    TRACE("(%p, %p)\n", writer, components);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_OnPostRestore(struct CVssWriter *writer, void *components)
{
    TRACE("(%p, %p)\n", writer, components);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_OnPostSnapshot(struct CVssWriter *writer, void *components)
{
    TRACE("(%p, %p)\n", writer, components);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_OnBackOffIOOnVolume(struct CVssWriter *writer, LPWSTR volume,
    VSS_ID snapshot_id, VSS_ID provider_id)
{
    TRACE("(%p, %s, %s, %s)\n", writer, debugstr_w(volume),
          debugstr_guid(&snapshot_id), debugstr_guid(&provider_id));
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_OnContinueIOOnVolume(struct CVssWriter *writer, LPWSTR volume,
    VSS_ID snapshot_id, VSS_ID provider_id)
{
    TRACE("(%p, %s, %s, %s)\n", writer, debugstr_w(volume),
          debugstr_guid(&snapshot_id), debugstr_guid(&provider_id));
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_OnVSSShutdown(struct CVssWriter *writer)
{
    TRACE("(%p)\n", writer);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssWriter_OnVSSApplicationStartup(struct CVssWriter *writer)
{
    TRACE("(%p)\n", writer);
    return TRUE;
}

/* CVssJetWriter methods */

HRESULT WINAPI VSSAPI_CVssJetWriter_Initialize(struct CVssJetWriter *writer, VSS_ID id,
    LPCWSTR name, BOOLEAN system_service, BOOLEAN bootable_state,
    LPCWSTR files_to_include, LPCWSTR files_to_exclude, DWORD timeout)
{
    struct vss_writer_state *state;

    FIXME("(%p, %s, %s, %u, %u, %s, %s, %lu)\n", writer, debugstr_guid(&id), debugstr_w(name),
          system_service, bootable_state, debugstr_w(files_to_include),
          debugstr_w(files_to_exclude), timeout);
    if (!writer) return E_INVALIDARG;
    state = ensure_writer_state(&writer->wrapper);
    if (state) state->writer_id = id;
    return S_OK;
}

void WINAPI VSSAPI_CVssJetWriter_Uninitialize(struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    if (writer) free_writer_state(&writer->wrapper);
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_AreComponentsSelected(const struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    return FALSE;
}

VSS_BACKUP_TYPE WINAPI VSSAPI_CVssJetWriter_GetBackupType(const struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    if (writer && writer->wrapper) return writer->wrapper->backup_type;
    return VSS_BT_UNDEFINED;
}

LONG WINAPI VSSAPI_CVssJetWriter_GetContext(const struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    if (writer && writer->wrapper) return writer->wrapper->context;
    return 0;
}

VSS_APPLICATION_LEVEL WINAPI VSSAPI_CVssJetWriter_GetCurrentLevel(const struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    if (writer && writer->wrapper) return writer->wrapper->level;
    return VSS_APP_FRONT_END;
}

GUID * WINAPI VSSAPI_CVssJetWriter_GetCurrentSnapshotSetId(const struct CVssJetWriter *writer, GUID *ret)
{
    TRACE("(%p, %p)\n", writer, ret);
    if (ret)
    {
        if (writer && writer->wrapper)
            *ret = writer->wrapper->snapshot_set_id;
        else
            memset(ret, 0, sizeof(*ret));
    }
    return ret;
}

LPCWSTR * WINAPI VSSAPI_CVssJetWriter_GetCurrentVolumeArray(const struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    return NULL;
}

UINT WINAPI VSSAPI_CVssJetWriter_GetCurrentVolumeCount(const struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    return 0;
}

VSS_RESTORE_TYPE WINAPI VSSAPI_CVssJetWriter_GetRestoreType(const struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    if (writer && writer->wrapper) return writer->wrapper->restore_type;
    return VSS_RTYPE_UNDEFINED;
}

HRESULT WINAPI VSSAPI_CVssJetWriter_GetSnapshotDeviceName(const struct CVssJetWriter *writer,
    LPCWSTR original_volume, LPCWSTR *snapshot_device)
{
    FIXME("(%p, %s, %p)\n", writer, debugstr_w(original_volume), snapshot_device);
    if (!original_volume || !snapshot_device) return E_INVALIDARG;
    *snapshot_device = NULL;
    return E_NOTIMPL;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_IsBootableSystemStateBackedUp(const struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    return FALSE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_IsPartialFileSupportEnabled(const struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    return FALSE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_IsPathAffected(const struct CVssJetWriter *writer, LPCWSTR path)
{
    TRACE("(%p, %s)\n", writer, debugstr_w(path));
    return FALSE;
}

HRESULT WINAPI VSSAPI_CVssJetWriter_SetWriterFailure(struct CVssJetWriter *writer, HRESULT hr)
{
    TRACE("(%p, %#lx)\n", writer, hr);
    if (!writer) return E_INVALIDARG;
    if (writer->wrapper) writer->wrapper->failure_hr = hr;
    return S_OK;
}

void WINAPI VSSAPI_CVssJetWriter_OnAbortBegin(struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
}

void WINAPI VSSAPI_CVssJetWriter_OnAbortEnd(struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnIdentify(struct CVssJetWriter *writer, void *metadata)
{
    TRACE("(%p, %p)\n", writer, metadata);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnPrepareBackupBegin(struct CVssJetWriter *writer, void *components)
{
    TRACE("(%p, %p)\n", writer, components);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnPrepareBackupEnd(struct CVssJetWriter *writer, void *components, BOOLEAN succeeded)
{
    TRACE("(%p, %p, %u)\n", writer, components, succeeded);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnPrepareSnapshotBegin(struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnPrepareSnapshotEnd(struct CVssJetWriter *writer, BOOLEAN succeeded)
{
    TRACE("(%p, %u)\n", writer, succeeded);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnFreezeBegin(struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnFreezeEnd(struct CVssJetWriter *writer, BOOLEAN succeeded)
{
    TRACE("(%p, %u)\n", writer, succeeded);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnThawBegin(struct CVssJetWriter *writer)
{
    TRACE("(%p)\n", writer);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnThawEnd(struct CVssJetWriter *writer, BOOLEAN succeeded)
{
    TRACE("(%p, %u)\n", writer, succeeded);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnPostSnapshot(struct CVssJetWriter *writer, void *components)
{
    TRACE("(%p, %p)\n", writer, components);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnBackupCompleteBegin(struct CVssJetWriter *writer, void *components)
{
    TRACE("(%p, %p)\n", writer, components);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnBackupCompleteEnd(struct CVssJetWriter *writer, void *components, BOOLEAN succeeded)
{
    TRACE("(%p, %p, %u)\n", writer, components, succeeded);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnPreRestoreBegin(struct CVssJetWriter *writer, void *components)
{
    TRACE("(%p, %p)\n", writer, components);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnPreRestoreEnd(struct CVssJetWriter *writer, void *components, BOOLEAN succeeded)
{
    TRACE("(%p, %p, %u)\n", writer, components, succeeded);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnPostRestoreBegin(struct CVssJetWriter *writer, void *components)
{
    TRACE("(%p, %p)\n", writer, components);
    return TRUE;
}

BOOLEAN WINAPI VSSAPI_CVssJetWriter_OnPostRestoreEnd(struct CVssJetWriter *writer, void *components, BOOLEAN succeeded)
{
    TRACE("(%p, %p, %u)\n", writer, components, succeeded);
    return TRUE;
}

/* Free C / COM factory functions */

HRESULT WINAPI CreateVssBackupComponentsInternal(IVssBackupComponents **backup)
{
    FIXME("(%p)\n", backup);
    if (!backup) return E_INVALIDARG;
    *backup = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI VSSAPI_CreateVssBackupComponents(IVssBackupComponents **backup)
{
    return CreateVssBackupComponentsInternal(backup);
}

HRESULT WINAPI CreateVssExamineWriterMetadataInternal(BSTR xml, IVssExamineWriterMetadata **metadata)
{
    FIXME("(%s, %p)\n", debugstr_w(xml), metadata);
    if (!metadata) return E_INVALIDARG;
    *metadata = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI VSSAPI_CreateVssExamineWriterMetadata(BSTR xml, IVssExamineWriterMetadata **metadata)
{
    return CreateVssExamineWriterMetadataInternal(xml, metadata);
}

HRESULT WINAPI CreateVssExpressWriterInternal(void **writer)
{
    FIXME("(%p)\n", writer);
    if (!writer) return E_INVALIDARG;
    *writer = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateVssSnapshotSetDescription(VSS_ID snapshot_set_id, LONG context, void **snapshot_set)
{
    FIXME("(%s, %#lx, %p)\n", debugstr_guid(&snapshot_set_id), context, snapshot_set);
    if (!snapshot_set) return E_INVALIDARG;
    *snapshot_set = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI LoadVssSnapshotSetDescription(LPCWSTR xml, void **snapshot_set, VSS_ID snapshot_set_id)
{
    FIXME("(%s, %p, %s)\n", debugstr_w(xml), snapshot_set, debugstr_guid(&snapshot_set_id));
    if (!xml || !snapshot_set) return E_INVALIDARG;
    *snapshot_set = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateWriter(void *wrapper, void **writer)
{
    FIXME("(%p, %p)\n", wrapper, writer);
    if (!writer) return E_INVALIDARG;
    *writer = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateWriterEx(void *wrapper, void **writer)
{
    FIXME("(%p, %p)\n", wrapper, writer);
    if (!writer) return E_INVALIDARG;
    *writer = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetProviderMgmtInterfaceInternal(VSS_ID provider_id, IID iid, IUnknown **itf)
{
    FIXME("(%s, %s, %p)\n", debugstr_guid(&provider_id), debugstr_guid(&iid), itf);
    if (!itf) return E_INVALIDARG;
    *itf = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetProviderMgmtInterface(VSS_ID provider_id, IID iid, IUnknown **itf)
{
    return GetProviderMgmtInterfaceInternal(provider_id, iid, itf);
}

HRESULT WINAPI IsVolumeSnapshottedInternal(VSS_PWSZ volume, BOOL *snapshots_present, LONG *snapshot_compat)
{
    FIXME("(%s, %p, %p)\n", debugstr_w(volume), snapshots_present, snapshot_compat);
    if (!volume || !snapshots_present || !snapshot_compat) return E_INVALIDARG;
    *snapshots_present = FALSE;
    *snapshot_compat = 0;
    return S_OK;
}

HRESULT WINAPI IsVolumeSnapshotted(VSS_PWSZ volume, BOOL *snapshots_present, LONG *snapshot_compat)
{
    return IsVolumeSnapshottedInternal(volume, snapshots_present, snapshot_compat);
}

HRESULT WINAPI ShouldBlockRevertInternal(LPCWSTR volume, BOOL *block)
{
    FIXME("(%s, %p)\n", debugstr_w(volume), block);
    if (!volume || !block) return E_INVALIDARG;
    *block = FALSE;
    return S_OK;
}

HRESULT WINAPI ShouldBlockRevert(LPCWSTR volume, BOOL *block)
{
    return ShouldBlockRevertInternal(volume, block);
}

void WINAPI VssFreeSnapshotPropertiesInternal(VSS_SNAPSHOT_PROP *prop)
{
    TRACE("(%p)\n", prop);
    if (!prop) return;
    CoTaskMemFree(prop->m_pwszSnapshotDeviceObject);
    CoTaskMemFree(prop->m_pwszOriginalVolumeName);
    CoTaskMemFree(prop->m_pwszOriginatingMachine);
    CoTaskMemFree(prop->m_pwszServiceMachine);
    CoTaskMemFree(prop->m_pwszExposedName);
    CoTaskMemFree(prop->m_pwszExposedPath);
    memset(prop, 0, sizeof(*prop));
}

void WINAPI VssFreeSnapshotProperties(VSS_SNAPSHOT_PROP *prop)
{
    VssFreeSnapshotPropertiesInternal(prop);
}

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    FIXME("(%s, %s, %p)\n", debugstr_guid(clsid), debugstr_guid(riid), out);
    if (!out) return E_INVALIDARG;
    *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}
