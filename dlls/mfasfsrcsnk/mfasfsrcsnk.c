/*
 * Copyright 2024 Rémi Bernon for CodeWeavers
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

#include "media_source.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mfplat);

/***********************************************************************
 *              DllCanUnloadNow (mfasfsrcsnk.@)
 */
HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_FALSE;
}

/***********************************************************************
 *              DllGetClassObject (mfasfsrcsnk.@)
 */
HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    if (IsEqualGUID(clsid, &CLSID_AsfByteStreamPlugin))
        return IClassFactory_QueryInterface(&asf_byte_stream_plugin_factory, riid, out);

    *out = NULL;
    FIXME("Unknown clsid %s.\n", debugstr_guid(clsid));
    return CLASS_E_CLASSNOTAVAILABLE;
}

/***********************************************************************
 *              MFCreateASFContentInfo (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFContentInfo(void **content_info)
{
    FIXME("(%p): stub.\n", content_info);
    if (!content_info) return E_INVALIDARG;
    *content_info = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFIndexer (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFIndexer(void **indexer)
{
    FIXME("(%p): stub.\n", indexer);
    if (!indexer) return E_INVALIDARG;
    *indexer = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFIndexerByteStream (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFIndexerByteStream(IMFByteStream *content_bs, QWORD index_start_offset,
        IMFByteStream **index_bs)
{
    FIXME("(%p, %I64u, %p): stub.\n", content_bs, index_start_offset, index_bs);
    if (!index_bs) return E_INVALIDARG;
    *index_bs = NULL;
    if (!content_bs) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFMediaSink (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFMediaSink(IMFByteStream *bytestream, IMFMediaSink **media_sink)
{
    FIXME("(%p, %p): stub.\n", bytestream, media_sink);
    if (!media_sink) return E_INVALIDARG;
    *media_sink = NULL;
    if (!bytestream) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFMediaSinkActivate (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFMediaSinkActivate(LPCWSTR file_name, IUnknown *content_info,
        IMFActivate **activate)
{
    FIXME("(%s, %p, %p): stub.\n", debugstr_w(file_name), content_info, activate);
    if (!activate) return E_INVALIDARG;
    *activate = NULL;
    if (!file_name || !content_info) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFMediaSinkActivateFromByteStream (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFMediaSinkActivateFromByteStream(IMFByteStream *bytestream,
        IUnknown *content_info, IMFActivate **activate)
{
    FIXME("(%p, %p, %p): stub.\n", bytestream, content_info, activate);
    if (!activate) return E_INVALIDARG;
    *activate = NULL;
    if (!bytestream || !content_info) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFMediaSinkActivateNoInit (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFMediaSinkActivateNoInit(IMFActivate **activate)
{
    FIXME("(%p): stub.\n", activate);
    if (!activate) return E_INVALIDARG;
    *activate = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFMultiplexer (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFMultiplexer(void **mux)
{
    FIXME("(%p): stub.\n", mux);
    if (!mux) return E_INVALIDARG;
    *mux = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFMutex (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFMutex(IUnknown *outer, void **mutex)
{
    FIXME("(%p, %p): stub.\n", outer, mutex);
    if (!mutex) return E_INVALIDARG;
    *mutex = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFProfile (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFProfile(void **profile)
{
    FIXME("(%p): stub.\n", profile);
    if (!profile) return E_INVALIDARG;
    *profile = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFProfileFromPresentationDescriptor (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFProfileFromPresentationDescriptor(IMFPresentationDescriptor *pd,
        void **profile)
{
    FIXME("(%p, %p): stub.\n", pd, profile);
    if (!profile) return E_INVALIDARG;
    *profile = NULL;
    if (!pd) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFSplitter (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFSplitter(void **splitter)
{
    FIXME("(%p): stub.\n", splitter);
    if (!splitter) return E_INVALIDARG;
    *splitter = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFStreamConfig (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFStreamConfig(IUnknown *outer, void **config)
{
    FIXME("(%p, %p): stub.\n", outer, config);
    if (!config) return E_INVALIDARG;
    *config = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFStreamPrioritization (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFStreamPrioritization(IUnknown *outer, void **prioritization)
{
    FIXME("(%p, %p): stub.\n", outer, prioritization);
    if (!prioritization) return E_INVALIDARG;
    *prioritization = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFStreamSelector (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFStreamSelector(IUnknown *profile, void **selector)
{
    FIXME("(%p, %p): stub.\n", profile, selector);
    if (!selector) return E_INVALIDARG;
    *selector = NULL;
    if (!profile) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFStreamingMediaSink (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFStreamingMediaSink(IMFByteStream *bytestream, IMFMediaSink **media_sink)
{
    FIXME("(%p, %p): stub.\n", bytestream, media_sink);
    if (!media_sink) return E_INVALIDARG;
    *media_sink = NULL;
    if (!bytestream) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFStreamingMediaSinkActivate (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFStreamingMediaSinkActivate(IMFActivate *bs_activate,
        IUnknown *content_info, IMFActivate **activate)
{
    FIXME("(%p, %p, %p): stub.\n", bs_activate, content_info, activate);
    if (!activate) return E_INVALIDARG;
    *activate = NULL;
    if (!bs_activate || !content_info) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreateASFStreamingMediaSinkActivateNoInit (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreateASFStreamingMediaSinkActivateNoInit(IMFActivate **activate)
{
    FIXME("(%p): stub.\n", activate);
    if (!activate) return E_INVALIDARG;
    *activate = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *              MFCreatePresentationDescriptorFromASFProfile (mfasfsrcsnk.@)
 */
HRESULT WINAPI MFCreatePresentationDescriptorFromASFProfile(IUnknown *profile,
        IMFPresentationDescriptor **pd)
{
    FIXME("(%p, %p): stub.\n", profile, pd);
    if (!pd) return E_INVALIDARG;
    *pd = NULL;
    if (!profile) return E_INVALIDARG;
    return E_NOTIMPL;
}
