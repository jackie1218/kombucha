/*
 * Media Foundation Core (mfcore.dll)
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
#include "winstring.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mfcore);

/* Imported implementations from mf.dll */
extern HRESULT WINAPI AppendPropVariant(void *dest, void *src);
extern HRESULT WINAPI ConvertPropVariant(void *var, DWORD type);
extern HRESULT WINAPI CopyPropertyStore(void *dest, void *src, DWORD flags);
extern HRESULT WINAPI CreateNamedPropertyStore(void **store);
extern HRESULT WINAPI ExtractPropVariant(void *src, DWORD index, void *dest);
extern HRESULT WINAPI MFCreateAggregateSource(void *sources, void **agg_source);
extern HRESULT WINAPI MFCreateAppSourceProxy(void *source, void *callback, void **proxy);
extern HRESULT WINAPI MFCreateAudioRenderer(void *attrs, void **sink);
extern HRESULT WINAPI MFCreateAudioRendererActivate(void **activate);
extern HRESULT WINAPI MFCreateDeviceSource(void *attrs, void **source);
extern HRESULT WINAPI MFCreateDeviceSourceActivate(void *attrs, void **activate);
extern HRESULT WINAPI MFCreateEncryptedMediaExtensionsStoreActivate(void *activate, void *stream, LPCWSTR id, void **out);
extern HRESULT WINAPI MFCreateFileSchemePlugin(REFCLSID clsid, void **out);
extern HRESULT WINAPI MFCreateMediaProcessor(void **processor);
extern HRESULT WINAPI MFCreateMediaSession(void *config, void **session);
extern HRESULT WINAPI MFCreatePMPHost(DWORD flags, void **host, void **activate);
extern HRESULT WINAPI MFCreatePMPMediaSession(DWORD flags, void *config, void **session, void **activate);
extern HRESULT WINAPI MFCreatePMPServer(DWORD flags, void **server);
extern HRESULT WINAPI MFCreatePresentationClock(void **clock);
extern HRESULT WINAPI MFCreateSampleCopierMFT(void **copier);
extern HRESULT WINAPI MFCreateSampleGrabberSinkActivate(void *media_type, void *callback, void **activate);
extern HRESULT WINAPI MFCreateSequencerSegmentOffset(DWORD id, LONGLONG offset, void *var);
extern HRESULT WINAPI MFCreateSequencerSource(void *reserved, void **source);
extern HRESULT WINAPI MFCreateSequencerSourceRemoteStream(void *source, void *stream, void **remote);
extern HRESULT WINAPI MFCreateSimpleTypeHandler(void **handler);
extern HRESULT WINAPI MFCreateSoundEventSchemePlugin(REFCLSID clsid, void **out);
extern HRESULT WINAPI MFCreateStandardQualityManager(void **qm);
extern HRESULT WINAPI MFCreateTopoLoader(void **loader);
extern HRESULT WINAPI MFCreateTopology(void **topology);
extern HRESULT WINAPI MFCreateTopologyNode(DWORD type, void **node);
extern HRESULT WINAPI MFCreateWMAEncoderActivate(void *media_type, void *props, void **activate);
extern HRESULT WINAPI MFCreateWMVEncoderActivate(void *media_type, void *props, void **activate);
extern HRESULT WINAPI MFEnumDeviceSources(void *attrs, void ***sources, UINT32 *count);
extern HRESULT WINAPI MFGetMultipleServiceProviders(void *obj, REFGUID service, REFIID riid, void **out);
extern HRESULT WINAPI MFGetService(void *obj, REFGUID service, REFIID riid, void **out);
extern HRESULT WINAPI MFGetTopoNodeCurrentType(void *node, DWORD stream_idx, BOOL output, void **type);
extern HRESULT WINAPI MFReadSequencerSegmentOffset(void *var, DWORD *id, LONGLONG *offset);
extern HRESULT WINAPI MFRequireProtectedEnvironment(void *pd);
extern HRESULT WINAPI MFShutdownObject(void *obj);
extern HRESULT WINAPI MergePropertyStore(void *dest, void *src, DWORD flags);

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

HRESULT WINAPI DllGetActivationFactory(HSTRING class_id, void **factory)
{
    FIXME("(%p, %p) stub\n", class_id, factory);
    if (!factory)
        return E_INVALIDARG;
    *factory = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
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

HRESULT WINAPI mfcore_AppendPropVariant(void *dest, void *src)
{
    return AppendPropVariant(dest, src);
}

HRESULT WINAPI mfcore_ConvertPropVariant(void *var, DWORD type)
{
    return ConvertPropVariant(var, type);
}

HRESULT WINAPI mfcore_CopyPropertyStore(void *dest, void *src, DWORD flags)
{
    return CopyPropertyStore(dest, src, flags);
}

HRESULT WINAPI mfcore_CreateNamedPropertyStore(void **store)
{
    return CreateNamedPropertyStore(store);
}

HRESULT WINAPI mfcore_ExtractPropVariant(void *src, DWORD index, void *dest)
{
    return ExtractPropVariant(src, index, dest);
}

HRESULT WINAPI MFCopyMFMetadata(void *src, void *dest, DWORD flags, DWORD reserved)
{
    FIXME("(%p, %p, %#lx, %#lx) stub\n", src, dest, flags, reserved);
    if (!src || !dest)
        return E_POINTER;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCopyPropertyStore(void *dest, void *src)
{
    TRACE("(%p, %p)\n", dest, src);
    if (!dest || !src)
        return E_POINTER;
    return CopyPropertyStore(dest, src, 0);
}

HRESULT WINAPI MFCopyStreamMetadata(void *src, void *dest, DWORD flags)
{
    FIXME("(%p, %p, %#lx) stub\n", src, dest, flags);
    if (!src || !dest)
        return E_POINTER;
    return E_NOTIMPL;
}

HRESULT WINAPI mfcore_MFCreateAggregateSource(void *sources, void **agg_source)
{
    return MFCreateAggregateSource(sources, agg_source);
}

HRESULT WINAPI mfcore_MFCreateAppSourceProxy(void *source, void *callback, void **proxy)
{
    return MFCreateAppSourceProxy(source, callback, proxy);
}

HRESULT WINAPI mfcore_MFCreateAudioRenderer(void *attrs, void **sink)
{
    return MFCreateAudioRenderer(attrs, sink);
}

HRESULT WINAPI mfcore_MFCreateAudioRendererActivate(void **activate)
{
    return MFCreateAudioRendererActivate(activate);
}

HRESULT WINAPI mfcore_MFCreateDeviceSource(void *attrs, void **source)
{
    return MFCreateDeviceSource(attrs, source);
}

HRESULT WINAPI mfcore_MFCreateDeviceSourceActivate(void *attrs, void **activate)
{
    return MFCreateDeviceSourceActivate(attrs, activate);
}

HRESULT WINAPI mfcore_MFCreateEncryptedMediaExtensionsStoreActivate(void *activate, void *stream, LPCWSTR id, void **out)
{
    return MFCreateEncryptedMediaExtensionsStoreActivate(activate, stream, id, out);
}

HRESULT WINAPI MFCreateExtendedCameraIntrinsicModel(DWORD distortion_type, void **model)
{
    FIXME("(%lu, %p) stub\n", distortion_type, model);
    if (!model)
        return E_POINTER;
    *model = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MFCreateExtendedCameraIntrinsics(void **intrinsics)
{
    FIXME("(%p) stub\n", intrinsics);
    if (!intrinsics)
        return E_POINTER;
    *intrinsics = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI mfcore_MFCreateFileSchemePlugin(REFCLSID clsid, void **out)
{
    return MFCreateFileSchemePlugin(clsid, out);
}

HRESULT WINAPI MFCreateMFMetadataOnPropertyStore(void *store, void **metadata)
{
    FIXME("(%p, %p) stub\n", store, metadata);
    if (!store || !metadata)
        return E_POINTER;
    *metadata = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI mfcore_MFCreateMediaProcessor(void **processor)
{
    return MFCreateMediaProcessor(processor);
}

HRESULT WINAPI mfcore_MFCreateMediaSession(void *config, void **session)
{
    return MFCreateMediaSession(config, session);
}

HRESULT WINAPI mfcore_MFCreatePMPHost(DWORD flags, void **host, void **activate)
{
    return MFCreatePMPHost(flags, host, activate);
}

HRESULT WINAPI mfcore_MFCreatePMPMediaSession(DWORD flags, void *config, void **session, void **activate)
{
    return MFCreatePMPMediaSession(flags, config, session, activate);
}

HRESULT WINAPI mfcore_MFCreatePMPServer(DWORD flags, void **server)
{
    return MFCreatePMPServer(flags, server);
}

HRESULT WINAPI mfcore_MFCreatePresentationClock(void **clock)
{
    return MFCreatePresentationClock(clock);
}

HRESULT WINAPI MFCreatePresentationClockAsyncTimeSource(void **time_source)
{
    FIXME("(%p) stub\n", time_source);
    if (!time_source)
        return E_POINTER;
    *time_source = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI mfcore_MFCreateSampleCopierMFT(void **copier)
{
    return MFCreateSampleCopierMFT(copier);
}

HRESULT WINAPI mfcore_MFCreateSampleGrabberSinkActivate(void *media_type, void *callback, void **activate)
{
    return MFCreateSampleGrabberSinkActivate(media_type, callback, activate);
}

HRESULT WINAPI mfcore_MFCreateSequencerSegmentOffset(DWORD id, LONGLONG offset, void *var)
{
    return MFCreateSequencerSegmentOffset(id, offset, var);
}

HRESULT WINAPI mfcore_MFCreateSequencerSource(void *reserved, void **source)
{
    return MFCreateSequencerSource(reserved, source);
}

HRESULT WINAPI mfcore_MFCreateSequencerSourceRemoteStream(void *source, void *stream, void **remote)
{
    return MFCreateSequencerSourceRemoteStream(source, stream, remote);
}

HRESULT WINAPI mfcore_MFCreateSimpleTypeHandler(void **handler)
{
    return MFCreateSimpleTypeHandler(handler);
}

HRESULT WINAPI mfcore_MFCreateSoundEventSchemePlugin(REFCLSID clsid, void **out)
{
    return MFCreateSoundEventSchemePlugin(clsid, out);
}

HRESULT WINAPI mfcore_MFCreateStandardQualityManager(void **qm)
{
    return MFCreateStandardQualityManager(qm);
}

HRESULT WINAPI mfcore_MFCreateTopoLoader(void **loader)
{
    return MFCreateTopoLoader(loader);
}

HRESULT WINAPI mfcore_MFCreateTopology(void **topology)
{
    return MFCreateTopology(topology);
}

HRESULT WINAPI mfcore_MFCreateTopologyNode(DWORD type, void **node)
{
    return MFCreateTopologyNode(type, node);
}

HRESULT WINAPI MFCreateTransformWrapper(void *transform, void *attrs, void **wrapper)
{
    FIXME("(%p, %p, %p) stub\n", transform, attrs, wrapper);
    if (!transform || !wrapper)
        return E_POINTER;
    *wrapper = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI mfcore_MFCreateWMAEncoderActivate(void *media_type, void *props, void **activate)
{
    return MFCreateWMAEncoderActivate(media_type, props, activate);
}

HRESULT WINAPI mfcore_MFCreateWMVEncoderActivate(void *media_type, void *props, void **activate)
{
    return MFCreateWMVEncoderActivate(media_type, props, activate);
}

HRESULT WINAPI mfcore_MFEnumDeviceSources(void *attrs, void ***sources, UINT32 *count)
{
    return MFEnumDeviceSources(attrs, sources, count);
}

HRESULT WINAPI mfcore_MFGetMultipleServiceProviders(void *obj, REFGUID service, REFIID riid, void **out)
{
    return MFGetMultipleServiceProviders(obj, service, riid, out);
}

HRESULT WINAPI mfcore_MFGetService(void *obj, REFGUID service, REFIID riid, void **out)
{
    return MFGetService(obj, service, riid, out);
}

HRESULT WINAPI mfcore_MFGetTopoNodeCurrentType(void *node, DWORD stream_idx, BOOL output, void **type)
{
    return MFGetTopoNodeCurrentType(node, stream_idx, output, type);
}

HRESULT WINAPI mfcore_MFReadSequencerSegmentOffset(void *var, DWORD *id, LONGLONG *offset)
{
    return MFReadSequencerSegmentOffset(var, id, offset);
}

HRESULT WINAPI mfcore_MFRequireProtectedEnvironment(void *pd)
{
    return MFRequireProtectedEnvironment(pd);
}

HRESULT WINAPI mfcore_MFShutdownObject(void *obj)
{
    return MFShutdownObject(obj);
}

HRESULT WINAPI mfcore_MergePropertyStore(void *dest, void *src, DWORD flags)
{
    return MergePropertyStore(dest, src, flags);
}
