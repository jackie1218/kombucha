/*
 * Windows Image Acquisition (WIA) service helper functions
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
#include <stdio.h>

#include "windef.h"
#include "winbase.h"
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wia);

HRESULT WINAPI wiasCreateChildAppItem(BYTE *parent_ctx, LONG item_flags, BSTR item_name,
        BSTR full_item_name, BYTE **out_ctx)
{
    FIXME("(%p, %#lx, %s, %s, %p) stub\n",
            parent_ctx, item_flags, debugstr_w(item_name), debugstr_w(full_item_name), out_ctx);
    if (out_ctx) *out_ctx = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI wiasCreateDrvItem(LONG object_flags, BSTR item_name, BSTR full_item_name,
        void *mini_drv, LONG dev_spec_ctx_size, BYTE **dev_spec_ctx, void **drv_item)
{
    FIXME("(%#lx, %s, %s, %p, %ld, %p, %p) stub\n",
            object_flags, debugstr_w(item_name), debugstr_w(full_item_name),
            mini_drv, dev_spec_ctx_size, dev_spec_ctx, drv_item);
    if (dev_spec_ctx) *dev_spec_ctx = NULL;
    if (drv_item) *drv_item = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI wiasCreateLogInstance(BYTE *wia_ctx, void **wia_log)
{
    FIXME("(%p, %p) stub\n", wia_ctx, wia_log);
    if (wia_log) *wia_log = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI wiasCreatePropContext(ULONG num_prop_spec, void *prop_spec, ULONG num_props,
        void *prop_id, void *context)
{
    FIXME("(%lu, %p, %lu, %p, %p) stub\n", num_prop_spec, prop_spec, num_props, prop_id, context);
    return E_NOTIMPL;
}

void WINAPIV wiasDebugError(HINSTANCE hinst, LPCSTR fmt, ...)
{
    TRACE("(%p, %s)\n", hinst, debugstr_a(fmt));
}

void WINAPIV wiasDebugTrace(HINSTANCE hinst, LPCSTR fmt, ...)
{
    TRACE("(%p, %s)\n", hinst, debugstr_a(fmt));
}

HRESULT WINAPI wiasDownSampleBuffer(LONG flags, void *info)
{
    FIXME("(%#lx, %p) stub\n", flags, info);
    return E_NOTIMPL;
}

LPSTR WINAPIV wiasFormatArgs(LPCSTR fmt, ...)
{
    static char buf[512];
    va_list args;

    if (!fmt) return NULL;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    return buf;
}

HRESULT WINAPI wiasFreePropContext(void *context)
{
    TRACE("(%p)\n", context);
    return S_OK;
}

HRESULT WINAPI wiasGetChangedValueFloat(BYTE *wia_ctx, void *context, BOOL no_validation,
        PROPID prop_id, void *info)
{
    FIXME("(%p, %p, %d, %#lx, %p) stub\n", wia_ctx, context, no_validation, prop_id, info);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasGetChangedValueGuid(BYTE *wia_ctx, void *context, BOOL no_validation,
        PROPID prop_id, void *info)
{
    FIXME("(%p, %p, %d, %#lx, %p) stub\n", wia_ctx, context, no_validation, prop_id, info);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasGetChangedValueLong(BYTE *wia_ctx, void *context, BOOL no_validation,
        PROPID prop_id, void *info)
{
    FIXME("(%p, %p, %d, %#lx, %p) stub\n", wia_ctx, context, no_validation, prop_id, info);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasGetChangedValueStr(BYTE *wia_ctx, void *context, BOOL no_validation,
        PROPID prop_id, void *info)
{
    FIXME("(%p, %p, %d, %#lx, %p) stub\n", wia_ctx, context, no_validation, prop_id, info);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasGetChildrenContexts(BYTE *parent_ctx, ULONG *num_children, BYTE ***children)
{
    FIXME("(%p, %p, %p) stub\n", parent_ctx, num_children, children);
    if (num_children) *num_children = 0;
    if (children) *children = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI wiasGetContextFromName(BYTE *wia_ctx, LONG flags, BSTR name, BYTE **out_ctx)
{
    FIXME("(%p, %#lx, %s, %p) stub\n", wia_ctx, flags, debugstr_w(name), out_ctx);
    if (out_ctx) *out_ctx = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI wiasGetDrvItem(BYTE *wia_ctx, void **drv_item)
{
    FIXME("(%p, %p) stub\n", wia_ctx, drv_item);
    if (drv_item) *drv_item = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI wiasGetImageInformation(BYTE *wia_ctx, LONG flags, void *info)
{
    FIXME("(%p, %#lx, %p) stub\n", wia_ctx, flags, info);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasGetItemType(BYTE *wia_ctx, LONG *type)
{
    FIXME("(%p, %p) stub\n", wia_ctx, type);
    if (type) *type = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI wiasGetPropertyAttributes(BYTE *wia_ctx, LONG num_prop_spec, void *prop_spec,
        ULONG *access_flags, void *prop_var)
{
    FIXME("(%p, %ld, %p, %p, %p) stub\n", wia_ctx, num_prop_spec, prop_spec, access_flags, prop_var);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasGetRootItem(BYTE *wia_ctx, BYTE **root_ctx)
{
    FIXME("(%p, %p) stub\n", wia_ctx, root_ctx);
    if (root_ctx) *root_ctx = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI wiasIsPropChanged(PROPID prop_id, void *context, BOOL *changed)
{
    FIXME("(%#lx, %p, %p) stub\n", prop_id, context, changed);
    if (changed) *changed = FALSE;
    return S_OK;
}

HRESULT WINAPI wiasParseEndorserString(BYTE *wia_ctx, LONG flags, void *info, BSTR *out_str)
{
    FIXME("(%p, %#lx, %p, %p) stub\n", wia_ctx, flags, info, out_str);
    if (out_str) *out_str = NULL;
    return E_NOTIMPL;
}

void WINAPI wiasPrintDebugHResult(HINSTANCE hinst, HRESULT hr)
{
    TRACE("(%p, %#lx)\n", hinst, hr);
}

HRESULT WINAPI wiasQueueEvent(BSTR device_id, const GUID *event_guid, BSTR full_item_name)
{
    FIXME("(%s, %s, %s) stub\n", debugstr_w(device_id), debugstr_guid(event_guid), debugstr_w(full_item_name));
    return E_NOTIMPL;
}

HRESULT WINAPI wiasReadMultiple(BYTE *wia_ctx, ULONG count, const void *prop_spec,
        void *prop_var, void *prop_var_old)
{
    FIXME("(%p, %lu, %p, %p, %p) stub\n", wia_ctx, count, prop_spec, prop_var, prop_var_old);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasReadPropBin(BYTE *wia_ctx, PROPID prop_id, BYTE **val, BYTE **val_old, BOOL must_exist)
{
    FIXME("(%p, %#lx, %p, %p, %d) stub\n", wia_ctx, prop_id, val, val_old, must_exist);
    if (val) *val = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI wiasReadPropFloat(BYTE *wia_ctx, PROPID prop_id, FLOAT *val, FLOAT *val_old, BOOL must_exist)
{
    FIXME("(%p, %#lx, %p, %p, %d) stub\n", wia_ctx, prop_id, val, val_old, must_exist);
    if (val) *val = 0.0f;
    return E_NOTIMPL;
}

HRESULT WINAPI wiasReadPropGuid(BYTE *wia_ctx, PROPID prop_id, GUID *val, GUID *val_old, BOOL must_exist)
{
    FIXME("(%p, %#lx, %p, %p, %d) stub\n", wia_ctx, prop_id, val, val_old, must_exist);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasReadPropLong(BYTE *wia_ctx, PROPID prop_id, LONG *val, LONG *val_old, BOOL must_exist)
{
    FIXME("(%p, %#lx, %p, %p, %d) stub\n", wia_ctx, prop_id, val, val_old, must_exist);
    if (val) *val = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI wiasReadPropStr(BYTE *wia_ctx, PROPID prop_id, BSTR *val, BSTR *val_old, BOOL must_exist)
{
    FIXME("(%p, %#lx, %p, %p, %d) stub\n", wia_ctx, prop_id, val, val_old, must_exist);
    if (val) *val = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI wiasSendEndOfPage(BYTE *wia_ctx, LONG page_count, void *info)
{
    FIXME("(%p, %ld, %p) stub\n", wia_ctx, page_count, info);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasSetItemPropAttribs(BYTE *wia_ctx, LONG num_prop_spec, void *prop_spec, void *prop_info)
{
    FIXME("(%p, %ld, %p, %p) stub\n", wia_ctx, num_prop_spec, prop_spec, prop_info);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasSetItemPropNames(BYTE *wia_ctx, LONG num_item_props, PROPID *prop_id, LPOLESTR *prop_names)
{
    FIXME("(%p, %ld, %p, %p) stub\n", wia_ctx, num_item_props, prop_id, prop_names);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasSetPropChanged(PROPID prop_id, void *context, BOOL changed)
{
    FIXME("(%#lx, %p, %d) stub\n", prop_id, context, changed);
    return S_OK;
}

HRESULT WINAPI wiasSetPropertyAttributes(BYTE *wia_ctx, LONG num_prop_spec, void *prop_spec,
        ULONG *access_flags, void *prop_var)
{
    FIXME("(%p, %ld, %p, %p, %p) stub\n", wia_ctx, num_prop_spec, prop_spec, access_flags, prop_var);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasSetValidFlag(BYTE *wia_ctx, PROPID prop_id, ULONG nom, ULONG valid_bits)
{
    FIXME("(%p, %#lx, %#lx, %#lx) stub\n", wia_ctx, prop_id, nom, valid_bits);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasSetValidListFloat(BYTE *wia_ctx, PROPID prop_id, ULONG count, FLOAT nom, FLOAT *values)
{
    FIXME("(%p, %#lx, %lu, %f, %p) stub\n", wia_ctx, prop_id, count, nom, values);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasSetValidListGuid(BYTE *wia_ctx, PROPID prop_id, ULONG count, GUID nom, GUID *values)
{
    FIXME("(%p, %#lx, %lu, %s, %p) stub\n", wia_ctx, prop_id, count, debugstr_guid(&nom), values);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasSetValidListLong(BYTE *wia_ctx, PROPID prop_id, ULONG count, LONG nom, LONG *values)
{
    FIXME("(%p, %#lx, %lu, %ld, %p) stub\n", wia_ctx, prop_id, count, nom, values);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasSetValidListStr(BYTE *wia_ctx, PROPID prop_id, ULONG count, BSTR nom, BSTR *values)
{
    FIXME("(%p, %#lx, %lu, %s, %p) stub\n", wia_ctx, prop_id, count, debugstr_w(nom), values);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasSetValidRangeFloat(BYTE *wia_ctx, PROPID prop_id, FLOAT min_val, FLOAT nom,
        FLOAT max_val, FLOAT step)
{
    FIXME("(%p, %#lx, %f, %f, %f, %f) stub\n", wia_ctx, prop_id, min_val, nom, max_val, step);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasSetValidRangeLong(BYTE *wia_ctx, PROPID prop_id, LONG min_val, LONG nom,
        LONG max_val, LONG step)
{
    FIXME("(%p, %#lx, %ld, %ld, %ld, %ld) stub\n", wia_ctx, prop_id, min_val, nom, max_val, step);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasUpdateScanRect(BYTE *wia_ctx, void *context, LONG width, LONG height)
{
    FIXME("(%p, %p, %ld, %ld) stub\n", wia_ctx, context, width, height);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasUpdateValidFormat(BYTE *wia_ctx, void *context, void *mini_drv)
{
    FIXME("(%p, %p, %p) stub\n", wia_ctx, context, mini_drv);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasValidateItemProperties(BYTE *wia_ctx, ULONG num_prop_spec, const void *prop_spec)
{
    FIXME("(%p, %lu, %p) stub\n", wia_ctx, num_prop_spec, prop_spec);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasWriteBufToFile(LONG flags, void *info)
{
    FIXME("(%#lx, %p) stub\n", flags, info);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasWriteMultiple(BYTE *wia_ctx, ULONG count, const void *prop_spec, const void *prop_var)
{
    FIXME("(%p, %lu, %p, %p) stub\n", wia_ctx, count, prop_spec, prop_var);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasWritePageBufToFile(void *info)
{
    FIXME("(%p) stub\n", info);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasWritePageBufToStream(void *info, IStream *stream)
{
    FIXME("(%p, %p) stub\n", info, stream);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasWritePropBin(BYTE *wia_ctx, PROPID prop_id, LONG count, BYTE *val)
{
    FIXME("(%p, %#lx, %ld, %p) stub\n", wia_ctx, prop_id, count, val);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasWritePropFloat(BYTE *wia_ctx, PROPID prop_id, FLOAT val)
{
    FIXME("(%p, %#lx, %f) stub\n", wia_ctx, prop_id, val);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasWritePropGuid(BYTE *wia_ctx, PROPID prop_id, GUID val)
{
    FIXME("(%p, %#lx, %s) stub\n", wia_ctx, prop_id, debugstr_guid(&val));
    return E_NOTIMPL;
}

HRESULT WINAPI wiasWritePropLong(BYTE *wia_ctx, PROPID prop_id, LONG val)
{
    FIXME("(%p, %#lx, %ld) stub\n", wia_ctx, prop_id, val);
    return E_NOTIMPL;
}

HRESULT WINAPI wiasWritePropStr(BYTE *wia_ctx, PROPID prop_id, BSTR val)
{
    FIXME("(%p, %#lx, %s) stub\n", wia_ctx, prop_id, debugstr_w(val));
    return E_NOTIMPL;
}
