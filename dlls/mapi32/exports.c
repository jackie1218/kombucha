/*
 * Clean-room Win11 mapi32.dll exports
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
#include <stdlib.h>
#include <string.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "objbase.h"
#include "mapi.h"
#include "mapix.h"
#include "mapidefs.h"
#include "mapicode.h"
#include "mapiutil.h"
#include "mapival.h"
#include "mapiguid.h"
#include "wine/debug.h"
#include "util.h"

WINE_DEFAULT_DEBUG_CHANNEL(mapi);

static int hex_val(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/**************************************************************************
 *  FtAdcFt (mapi32.@)
 */
LONGLONG WINAPI MAPI32_FtAdcFt(FILETIME ft1, FILETIME ft2, WORD *carry)
{
    ULONGLONG a = ((ULONGLONG)ft1.dwHighDateTime << 32) | ft1.dwLowDateTime;
    ULONGLONG b = ((ULONGLONG)ft2.dwHighDateTime << 32) | ft2.dwLowDateTime;
    ULONGLONG c = (carry && *carry) ? 1 : 0;
    ULONGLONG sum = a + b;
    WORD out_carry = (sum < a) ? 1 : 0;
    ULONGLONG total = sum + c;
    if (total < sum)
        out_carry = 1;
    if (carry)
        *carry = out_carry;
    return (LONGLONG)total;
}

/**************************************************************************
 *  FtDivFtBogus (mapi32.@)
 */
LONGLONG WINAPI MAPI32_FtDivFtBogus(FILETIME dividend, FILETIME divisor, DWORD shift)
{
    ULONGLONG num = ((ULONGLONG)dividend.dwHighDateTime << 32) | dividend.dwLowDateTime;
    ULONGLONG den = ((ULONGLONG)divisor.dwHighDateTime << 32) | divisor.dwLowDateTime;

    if (shift < 64)
        den >>= shift;
    else
        den = 0;

    if (!den)
        return 0;
    return (LONGLONG)(num / den);
}

/**************************************************************************
 *  ScBinFromHexBounded (mapi32.@)
 */
SCODE WINAPI ScBinFromHexBounded(LPWSTR hex_w, LPBYTE out, ULONG max_bytes)
{
    const char *s = (const char *)hex_w;
    ULONG count = 0;

    TRACE("(%p, %p, %lu)\n", hex_w, out, max_bytes);

    if (!s || !out) return MAPI_E_INVALID_PARAMETER;

    while (*s)
    {
        int hi, lo;
        if (count >= max_bytes)
            return MAPI_E_INVALID_PARAMETER;
        hi = hex_val(s[0]);
        lo = s[1] ? hex_val(s[1]) : -1;
        if (hi < 0 || lo < 0)
            return MAPI_E_INVALID_PARAMETER;
        out[count++] = (BYTE)((hi << 4) | lo);
        s += 2;
    }
    return S_OK;
}

/**************************************************************************
 *  FBadRglpNameID (mapi32.@)
 */
BOOL WINAPI FBadRglpNameID(LPMAPINAMEID *names, ULONG count)
{
    ULONG i;

    TRACE("(%p, %lu)\n", names, count);

    if (!count) return FALSE;
    if (!names) return TRUE;

    for (i = 0; i < count; i++)
    {
        LPMAPINAMEID name = names[i];
        if (!name || !name->lpguid)
            return TRUE;
        if (name->ulKind != MNID_ID && name->ulKind != MNID_STRING)
            return TRUE;
        if (name->ulKind == MNID_STRING && !name->Kind.lpwstrName)
            return TRUE;
    }
    return FALSE;
}

/**************************************************************************
 *  FBadSortOrderSet (mapi32.@)
 */
ULONG WINAPI FBadSortOrderSet(LPSSortOrderSet sos)
{
    ULONG i;

    TRACE("(%p)\n", sos);

    if (!sos) return TRUE;
    if (sos->cCategories > sos->cSorts || sos->cExpanded > sos->cCategories)
        return TRUE;

    for (i = 0; i < sos->cSorts; i++)
    {
        if (FBadPropTag(sos->aSort[i].ulPropTag))
            return TRUE;
    }
    return FALSE;
}

/**************************************************************************
 *  FBadRestriction (mapi32.@)
 */
ULONG WINAPI FBadRestriction(LPSRestriction res)
{
    ULONG i;

    TRACE("(%p)\n", res);

    if (!res) return TRUE;

    switch (res->rt)
    {
    case RES_AND:
        if (res->res.resAnd.cRes && !res->res.resAnd.lpRes)
            return TRUE;
        for (i = 0; i < res->res.resAnd.cRes; i++)
            if (FBadRestriction(&res->res.resAnd.lpRes[i]))
                return TRUE;
        return FALSE;
    case RES_OR:
        if (res->res.resOr.cRes && !res->res.resOr.lpRes)
            return TRUE;
        for (i = 0; i < res->res.resOr.cRes; i++)
            if (FBadRestriction(&res->res.resOr.lpRes[i]))
                return TRUE;
        return FALSE;
    case RES_NOT:
        return FBadRestriction(res->res.resNot.lpRes);
    case RES_CONTENT:
        if (FBadPropTag(res->res.resContent.ulPropTag))
            return TRUE;
        return FBadProp(res->res.resContent.lpProp);
    case RES_PROPERTY:
        if (FBadPropTag(res->res.resProperty.ulPropTag))
            return TRUE;
        return FBadProp(res->res.resProperty.lpProp);
    case RES_COMPAREPROPS:
        return FBadPropTag(res->res.resCompareProps.ulPropTag1)
                || FBadPropTag(res->res.resCompareProps.ulPropTag2);
    case RES_BITMASK:
        return FBadPropTag(res->res.resBitMask.ulPropTag);
    case RES_SIZE:
        return FBadPropTag(res->res.resSize.ulPropTag);
    case RES_EXIST:
        return FBadPropTag(res->res.resExist.ulPropTag);
    case RES_SUBRESTRICTION:
        if (FBadPropTag(res->res.resSub.ulSubObject))
            return TRUE;
        return FBadRestriction(res->res.resSub.lpRes);
    case RES_COMMENT:
        if (res->res.resComment.cValues && !res->res.resComment.lpProp)
            return TRUE;
        if (res->res.resComment.lpRes && FBadRestriction(res->res.resComment.lpRes))
            return TRUE;
        return FALSE;
    default:
        return TRUE;
    }
}

/**************************************************************************
 *  HrValidateParametersValist (mapi32.@)
 */
HRESULT WINAPI HrValidateParametersValist(DWORD method, void *args)
{
    TRACE("(%lu, %p)\n", method, args);
    return S_OK;
}

/**************************************************************************
 *  Idle routine manager
 */
struct mapi_idle_entry
{
    struct mapi_idle_entry *next;
    void (WINAPI *pfn)(LPVOID);
    LPVOID ctx;
    short prio;
    ULONG csec;
    USHORT flags;
    BOOL enabled;
};

static CRITICAL_SECTION mapi_idle_cs;
static CRITICAL_SECTION_DEBUG mapi_idle_cs_debug =
{
    0, 0, &mapi_idle_cs,
    { &mapi_idle_cs_debug.ProcessLocksList, &mapi_idle_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": mapi_idle_cs") }
};
static CRITICAL_SECTION mapi_idle_cs = { &mapi_idle_cs_debug, -1, 0, 0, 0, 0 };
static LONG mapi_idle_ref = 0;
static struct mapi_idle_entry *mapi_idle_head = NULL;

LONG WINAPI MAPIInitIdle(LPVOID reserved)
{
    TRACE("(%p)\n", reserved);
    EnterCriticalSection(&mapi_idle_cs);
    mapi_idle_ref++;
    LeaveCriticalSection(&mapi_idle_cs);
    return 0;
}

void WINAPI MAPIDeinitIdle(void)
{
    TRACE("()\n");
    EnterCriticalSection(&mapi_idle_cs);
    if (mapi_idle_ref > 0)
        mapi_idle_ref--;
    if (!mapi_idle_ref)
    {
        struct mapi_idle_entry *cur = mapi_idle_head;
        while (cur)
        {
            struct mapi_idle_entry *next = cur->next;
            free(cur);
            cur = next;
        }
        mapi_idle_head = NULL;
    }
    LeaveCriticalSection(&mapi_idle_cs);
}

void * WINAPI FtgRegisterIdleRoutine(void (WINAPI *pfn)(LPVOID), LPVOID ctx,
        short prio, ULONG csec, USHORT flags)
{
    struct mapi_idle_entry *entry;

    TRACE("(%p, %p, %d, %lu, %#x)\n", pfn, ctx, prio, csec, flags);

    if (!pfn) return NULL;
    if (!(entry = calloc(1, sizeof(*entry))))
        return NULL;

    entry->pfn = pfn;
    entry->ctx = ctx;
    entry->prio = prio;
    entry->csec = csec;
    entry->flags = flags;
    entry->enabled = !(flags & 0x0010);

    EnterCriticalSection(&mapi_idle_cs);
    entry->next = mapi_idle_head;
    mapi_idle_head = entry;
    LeaveCriticalSection(&mapi_idle_cs);
    return entry;
}

void WINAPI EnableIdleRoutine(void *ftg, BOOL enable)
{
    struct mapi_idle_entry *cur;

    TRACE("(%p, %d)\n", ftg, enable);
    if (!ftg) return;

    EnterCriticalSection(&mapi_idle_cs);
    for (cur = mapi_idle_head; cur; cur = cur->next)
    {
        if (cur == ftg)
        {
            cur->enabled = !!enable;
            break;
        }
    }
    LeaveCriticalSection(&mapi_idle_cs);
}

void WINAPI DeregisterIdleRoutine(void *ftg)
{
    struct mapi_idle_entry **pp;

    TRACE("(%p)\n", ftg);
    if (!ftg) return;

    EnterCriticalSection(&mapi_idle_cs);
    for (pp = &mapi_idle_head; *pp; pp = &(*pp)->next)
    {
        if (*pp == ftg)
        {
            struct mapi_idle_entry *dead = *pp;
            *pp = dead->next;
            free(dead);
            break;
        }
    }
    LeaveCriticalSection(&mapi_idle_cs);
}

void WINAPI ChangeIdleRoutine(void *ftg, void (WINAPI *pfn)(LPVOID), LPVOID ctx,
        short prio, ULONG csec, USHORT flags, USHORT change_flags)
{
    struct mapi_idle_entry *cur;

    TRACE("(%p, %p, %p, %d, %lu, %#x, %#x)\n", ftg, pfn, ctx, prio, csec, flags, change_flags);
    if (!ftg) return;

    EnterCriticalSection(&mapi_idle_cs);
    for (cur = mapi_idle_head; cur; cur = cur->next)
    {
        if (cur == ftg)
        {
            if (change_flags & 0x0001) cur->pfn = pfn;
            if (change_flags & 0x0002) cur->ctx = ctx;
            if (change_flags & 0x0004) cur->prio = prio;
            if (change_flags & 0x0008) cur->csec = csec;
            if (change_flags & 0x0010) cur->flags = flags;
            break;
        }
    }
    LeaveCriticalSection(&mapi_idle_cs);
}

/**************************************************************************
 *  HrAllocAdviseSink (mapi32.@)
 */
struct mapi_advise_sink
{
    IMAPIAdviseSink IMAPIAdviseSink_iface;
    LONG ref;
    LPNOTIFCALLBACK callback;
    LPVOID context;
};

static inline struct mapi_advise_sink *impl_from_IMAPIAdviseSink(IMAPIAdviseSink *iface)
{
    return CONTAINING_RECORD(iface, struct mapi_advise_sink, IMAPIAdviseSink_iface);
}

static HRESULT WINAPI advise_sink_QueryInterface(IMAPIAdviseSink *iface, REFIID riid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_IMAPIAdviseSink))
    {
        IMAPIAdviseSink_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI advise_sink_AddRef(IMAPIAdviseSink *iface)
{
    struct mapi_advise_sink *sink = impl_from_IMAPIAdviseSink(iface);
    return InterlockedIncrement(&sink->ref);
}

static ULONG WINAPI advise_sink_Release(IMAPIAdviseSink *iface)
{
    struct mapi_advise_sink *sink = impl_from_IMAPIAdviseSink(iface);
    ULONG ref = InterlockedDecrement(&sink->ref);
    if (!ref) free(sink);
    return ref;
}

static HRESULT WINAPI advise_sink_OnNotify(IMAPIAdviseSink *iface, ULONG count, LPNOTIFICATION notifs)
{
    struct mapi_advise_sink *sink = impl_from_IMAPIAdviseSink(iface);
    if (sink->callback)
        return (HRESULT)sink->callback(sink->context, count, notifs);
    return S_OK;
}

static const IMAPIAdviseSinkVtbl advise_sink_vtbl =
{
    advise_sink_QueryInterface,
    advise_sink_AddRef,
    advise_sink_Release,
    advise_sink_OnNotify,
};

HRESULT WINAPI HrAllocAdviseSink(LPNOTIFCALLBACK callback, LPVOID context, LPMAPIADVISESINK *sink_out)
{
    struct mapi_advise_sink *sink;

    TRACE("(%p, %p, %p)\n", callback, context, sink_out);

    if (!sink_out) return MAPI_E_INVALID_PARAMETER;
    *sink_out = NULL;
    if (!callback) return MAPI_E_INVALID_PARAMETER;

    if (!(sink = calloc(1, sizeof(*sink))))
        return MAPI_E_NOT_ENOUGH_MEMORY;

    sink->IMAPIAdviseSink_iface.lpVtbl = &advise_sink_vtbl;
    sink->ref = 1;
    sink->callback = callback;
    sink->context = context;

    *sink_out = &sink->IMAPIAdviseSink_iface;
    return S_OK;
}

/**************************************************************************
 *  HrSzFromEntryID / HrEntryIDFromSz / EntryID helpers
 */
HRESULT WINAPI HrSzFromEntryID(ULONG cb, LPENTRYID eid, LPSTR *sz_out)
{
    static const char hex[] = "0123456789ABCDEF";
    const BYTE *bytes = (const BYTE *)eid;
    LPSTR buf;
    ULONG i;
    SCODE sc;

    TRACE("(%lu, %p, %p)\n", cb, eid, sz_out);

    if (!sz_out) return MAPI_E_INVALID_PARAMETER;
    *sz_out = NULL;
    if (cb && !eid) return MAPI_E_INVALID_PARAMETER;

    sc = MAPIAllocateBuffer(cb * 2 + 1, (LPVOID *)&buf);
    if (sc != S_OK) return sc;

    for (i = 0; i < cb; i++)
    {
        buf[i * 2]     = hex[bytes[i] >> 4];
        buf[i * 2 + 1] = hex[bytes[i] & 0x0f];
    }
    buf[cb * 2] = '\0';
    *sz_out = buf;
    return S_OK;
}

HRESULT WINAPI HrEntryIDFromSz(LPSTR sz, ULONG *cb_out, LPENTRYID *eid_out)
{
    size_t len, i;
    BYTE *buf;
    SCODE sc;

    TRACE("(%s, %p, %p)\n", debugstr_a(sz), cb_out, eid_out);

    if (!sz || !cb_out || !eid_out) return MAPI_E_INVALID_PARAMETER;
    *cb_out = 0;
    *eid_out = NULL;

    len = strlen(sz);
    if (len & 1) return MAPI_E_INVALID_PARAMETER;

    sc = MAPIAllocateBuffer((ULONG)(len / 2 ? len / 2 : 1), (LPVOID *)&buf);
    if (sc != S_OK) return sc;

    for (i = 0; i < len / 2; i++)
    {
        int hi = hex_val(sz[i * 2]);
        int lo = hex_val(sz[i * 2 + 1]);
        if (hi < 0 || lo < 0)
        {
            MAPIFreeBuffer(buf);
            return MAPI_E_INVALID_PARAMETER;
        }
        buf[i] = (BYTE)((hi << 4) | lo);
    }

    *cb_out = (ULONG)(len / 2);
    *eid_out = (LPENTRYID)buf;
    return S_OK;
}

HRESULT WINAPI HrComposeEID(LPMAPISESSION session, ULONG cb_store, LPBYTE store_rec,
        ULONG cb_eid, LPENTRYID eid, ULONG *cb_out, LPENTRYID *out)
{
    FIXME("(%p, %lu, %p, %lu, %p, %p, %p)\n", session, cb_store, store_rec, cb_eid, eid, cb_out, out);
    if (cb_out) *cb_out = 0;
    if (out) *out = NULL;
    return MAPI_E_NO_SUPPORT;
}

HRESULT WINAPI HrDecomposeEID(LPMAPISESSION session, ULONG cb_comp, LPENTRYID comp,
        ULONG *cb_store, LPENTRYID *store_out, ULONG *cb_eid, LPENTRYID *eid_out)
{
    FIXME("(%p, %lu, %p, %p, %p, %p, %p)\n", session, cb_comp, comp, cb_store, store_out, cb_eid, eid_out);
    if (cb_store) *cb_store = 0;
    if (store_out) *store_out = NULL;
    if (cb_eid) *cb_eid = 0;
    if (eid_out) *eid_out = NULL;
    return MAPI_E_NO_SUPPORT;
}

HRESULT WINAPI HrComposeMsgID(LPMAPISESSION session, ULONG cb_store, LPBYTE store_rec,
        ULONG cb_eid, LPENTRYID eid, LPSTR *sz_out)
{
    FIXME("(%p, %lu, %p, %lu, %p, %p)\n", session, cb_store, store_rec, cb_eid, eid, sz_out);
    if (sz_out) *sz_out = NULL;
    return MAPI_E_NO_SUPPORT;
}

HRESULT WINAPI HrDecomposeMsgID(LPMAPISESSION session, LPSTR sz, ULONG *cb_store,
        LPENTRYID *store_out, ULONG *cb_eid, LPENTRYID *eid_out)
{
    FIXME("(%p, %s, %p, %p, %p, %p)\n", session, debugstr_a(sz), cb_store, store_out, cb_eid, eid_out);
    if (cb_store) *cb_store = 0;
    if (store_out) *store_out = NULL;
    if (cb_eid) *cb_eid = 0;
    if (eid_out) *eid_out = NULL;
    return MAPI_E_NO_SUPPORT;
}

HRESULT WINAPI WrapStoreEntryID(ULONG flags, LPSTR dll_name, ULONG cb_orig,
        LPENTRYID orig, ULONG *cb_wrapped, LPENTRYID *wrapped)
{
    FIXME("(%#lx, %s, %lu, %p, %p, %p)\n", flags, debugstr_a(dll_name), cb_orig, orig, cb_wrapped, wrapped);
    if (!cb_wrapped || !wrapped) return MAPI_E_INVALID_PARAMETER;
    *cb_wrapped = 0;
    *wrapped = NULL;
    return MAPI_E_NO_SUPPORT;
}

/**************************************************************************
 *  ScCreateConversationIndex (mapi32.@)
 */
SCODE WINAPI ScCreateConversationIndex(ULONG cb_parent, LPBYTE parent,
        ULONG *cb_idx, LPBYTE *idx_out)
{
    FILETIME ft;
    ULONG out_len;
    BYTE *buf;
    SCODE sc;

    TRACE("(%lu, %p, %p, %p)\n", cb_parent, parent, cb_idx, idx_out);

    if (!cb_idx || !idx_out) return MAPI_E_INVALID_PARAMETER;
    *cb_idx = 0;
    *idx_out = NULL;

    GetSystemTimeAsFileTime(&ft);

    if (!cb_parent || !parent)
    {
        GUID guid;
        out_len = 22;
        sc = MAPIAllocateBuffer(out_len, (LPVOID *)&buf);
        if (sc != S_OK) return sc;
        buf[0] = 0x01;
        buf[1] = (BYTE)((ft.dwHighDateTime >> 16) & 0xff);
        buf[2] = (BYTE)((ft.dwHighDateTime >> 8) & 0xff);
        buf[3] = (BYTE)(ft.dwHighDateTime & 0xff);
        buf[4] = (BYTE)((ft.dwLowDateTime >> 24) & 0xff);
        buf[5] = (BYTE)((ft.dwLowDateTime >> 16) & 0xff);
        CoCreateGuid(&guid);
        memcpy(buf + 6, &guid, 16);
    }
    else
    {
        out_len = cb_parent + 5;
        sc = MAPIAllocateBuffer(out_len, (LPVOID *)&buf);
        if (sc != S_OK) return sc;
        memcpy(buf, parent, cb_parent);
        buf[cb_parent + 0] = (BYTE)((ft.dwLowDateTime >> 24) & 0x7f);
        buf[cb_parent + 1] = (BYTE)((ft.dwLowDateTime >> 16) & 0xff);
        buf[cb_parent + 2] = (BYTE)((ft.dwLowDateTime >> 8) & 0xff);
        buf[cb_parent + 3] = (BYTE)(ft.dwLowDateTime & 0xff);
        buf[cb_parent + 4] = 0x00;
    }

    *cb_idx = out_len;
    *idx_out = buf;
    return S_OK;
}

/**************************************************************************
 *  ScCountNotifications / ScCopyNotifications / ScRelocNotifications
 */
SCODE WINAPI ScCountNotifications(int count, LPNOTIFICATION notifs, ULONG *cb_out)
{
    ULONG total;

    TRACE("(%d, %p, %p)\n", count, notifs, cb_out);

    if (count < 0 || (count > 0 && !notifs)) return MAPI_E_INVALID_PARAMETER;
    total = (ULONG)count * sizeof(NOTIFICATION);
    if (cb_out) *cb_out = total;
    return S_OK;
}

SCODE WINAPI ScCopyNotifications(int count, LPNOTIFICATION notifs, LPVOID dst, ULONG *cb_out)
{
    ULONG total;

    TRACE("(%d, %p, %p, %p)\n", count, notifs, dst, cb_out);

    if (count < 0 || (count > 0 && (!notifs || !dst))) return MAPI_E_INVALID_PARAMETER;
    total = (ULONG)count * sizeof(NOTIFICATION);
    if (total)
        memcpy(dst, notifs, total);
    if (cb_out) *cb_out = total;
    return S_OK;
}

SCODE WINAPI ScRelocNotifications(int count, LPNOTIFICATION notifs, LPVOID base_old,
        LPVOID base_new, ULONG *cb_out)
{
    TRACE("(%d, %p, %p, %p, %p)\n", count, notifs, base_old, base_new, cb_out);

    if (count < 0 || (count > 0 && !notifs)) return MAPI_E_INVALID_PARAMETER;
    if (cb_out) *cb_out = (ULONG)count * sizeof(NOTIFICATION);
    return S_OK;
}

/**************************************************************************
 *  Path / Storage / Table / IMsg / TNEF / RTF / FormMgr / Wizard / OMI / CMC
 */
SCODE WINAPI ScUNCFromLocalPath(LPSTR local, LPSTR unc, UINT max_chars)
{
    size_t len;

    TRACE("(%s, %p, %u)\n", debugstr_a(local), unc, max_chars);

    if (!local || !unc || !max_chars) return MAPI_E_INVALID_PARAMETER;
    len = strlen(local);
    if (len >= max_chars) return MAPI_E_INVALID_PARAMETER;
    memcpy(unc, local, len + 1);
    return S_OK;
}

SCODE WINAPI ScLocalPathFromUNC(LPSTR unc, LPSTR local, UINT max_chars)
{
    size_t len;

    TRACE("(%s, %p, %u)\n", debugstr_a(unc), local, max_chars);

    if (!unc || !local || !max_chars) return MAPI_E_INVALID_PARAMETER;
    len = strlen(unc);
    if (len >= max_chars) return MAPI_E_INVALID_PARAMETER;
    memcpy(local, unc, len + 1);
    return S_OK;
}

SCODE WINAPI MapStorageSCode(SCODE sc)
{
    TRACE("(%#lx)\n", sc);

    switch (sc)
    {
    case S_OK:                         return S_OK;
    case STG_E_INVALIDFUNCTION:        return MAPI_E_NO_SUPPORT;
    case STG_E_FILENOTFOUND:           return MAPI_E_NOT_FOUND;
    case STG_E_PATHNOTFOUND:           return MAPI_E_NOT_FOUND;
    case STG_E_TOOMANYOPENFILES:       return MAPI_E_NOT_ENOUGH_RESOURCES;
    case STG_E_ACCESSDENIED:           return MAPI_E_NO_ACCESS;
    case STG_E_INVALIDHANDLE:          return MAPI_E_INVALID_PARAMETER;
    case STG_E_INSUFFICIENTMEMORY:     return MAPI_E_NOT_ENOUGH_MEMORY;
    case STG_E_INVALIDPOINTER:         return MAPI_E_INVALID_PARAMETER;
    case STG_E_INVALIDPARAMETER:       return MAPI_E_INVALID_PARAMETER;
    case STG_E_MEDIUMFULL:             return MAPI_E_NOT_ENOUGH_DISK;
    case STG_E_DISKISWRITEPROTECTED:   return MAPI_E_NO_ACCESS;
    default:                           return FAILED(sc) ? MAPI_E_CALL_FAILED : sc;
    }
}

HRESULT WINAPI BuildDisplayTable(LPALLOCATEBUFFER alloc, LPALLOCATEMORE alloc_more,
        LPFREEBUFFER free_buf, LPMALLOC malloc_obj, HINSTANCE hinst, UINT pages,
        LPVOID page_list, ULONG flags, LPMAPITABLE *table, LPTABLEDATA *tbl_data)
{
    FIXME("(%p, %p, %p, %p, %p, %u, %p, %#lx, %p, %p)\n", alloc, alloc_more, free_buf,
            malloc_obj, hinst, pages, page_list, flags, table, tbl_data);
    if (table) *table = NULL;
    if (tbl_data) *tbl_data = NULL;
    return MAPI_E_NO_SUPPORT;
}

SCODE WINAPI CreateTable(LPCIID iface, ALLOCATEBUFFER *alloc, ALLOCATEMORE *alloc_more,
        FREEBUFFER *free_buf, LPVOID reserved, ULONG tbl_type, ULONG idx_prop,
        LPSPropTagArray cols, LPTABLEDATA *tbl_data)
{
    FIXME("(%s, %p, %p, %p, %p, %lu, %#lx, %p, %p)\n", debugstr_guid(iface), alloc, alloc_more,
            free_buf, reserved, tbl_type, idx_prop, cols, tbl_data);
    if (tbl_data) *tbl_data = NULL;
    return MAPI_E_NO_SUPPORT;
}

HRESULT WINAPI HrAddColumns(LPMAPITABLE tbl, LPSPropTagArray cols,
        LPALLOCATEBUFFER alloc, LPFREEBUFFER free_buf)
{
    return HrAddColumnsEx(tbl, cols, alloc, free_buf, NULL);
}

HRESULT WINAPI HrAddColumnsEx(LPMAPITABLE tbl, LPSPropTagArray cols, LPALLOCATEBUFFER alloc,
        LPFREEBUFFER free_buf, void (*filter_fn)(LPSPropTagArray))
{
    FIXME("(%p, %p, %p, %p, %p)\n", tbl, cols, alloc, free_buf, filter_fn);
    if (!tbl || !cols) return MAPI_E_INVALID_PARAMETER;
    return IMAPITable_SetColumns(tbl, cols, 0);
}

HRESULT WINAPI HrIStorageFromStream(LPUNKNOWN stream, LPCIID iface, ULONG flags, LPSTORAGE *stg)
{
    FIXME("(%p, %s, %#lx, %p)\n", stream, debugstr_guid(iface), flags, stg);
    if (!stg) return MAPI_E_INVALID_PARAMETER;
    *stg = NULL;
    return MAPI_E_NO_SUPPORT;
}

HRESULT WINAPI HrValidateIPMSubtree(LPMDB mdb, ULONG flags, ULONG *prop_count,
        LPSPropValue *props, LPMAPIERROR *err)
{
    FIXME("(%p, %#lx, %p, %p, %p)\n", mdb, flags, prop_count, props, err);
    if (prop_count) *prop_count = 0;
    if (props) *props = NULL;
    if (err) *err = NULL;
    return MAPI_E_NO_SUPPORT;
}

SCODE WINAPI OpenIMsgSession(LPMALLOC malloc_obj, ULONG flags, LPVOID *sess)
{
    FIXME("(%p, %#lx, %p)\n", malloc_obj, flags, sess);
    if (!sess) return MAPI_E_INVALID_PARAMETER;
    *sess = NULL;
    return MAPI_E_NO_SUPPORT;
}

void WINAPI CloseIMsgSession(LPVOID sess)
{
    FIXME("(%p)\n", sess);
}

SCODE WINAPI OpenIMsgOnIStg(LPVOID sess, LPALLOCATEBUFFER alloc, LPALLOCATEMORE alloc_more,
        LPFREEBUFFER free_buf, LPMALLOC malloc_obj, LPVOID mapi_sup, LPSTORAGE stg,
        LPVOID rel_cb, ULONG rel_data, ULONG flags, LPMESSAGE *msg)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p, %#lx, %#lx, %p)\n", sess, alloc, alloc_more,
            free_buf, malloc_obj, mapi_sup, stg, rel_cb, rel_data, flags, msg);
    if (msg) *msg = NULL;
    return MAPI_E_NO_SUPPORT;
}

HRESULT WINAPI SetAttribIMsgOnIStg(LPVOID obj, LPSPropTagArray tags, LPVOID attrs,
        LPSPropProblemArray *probs)
{
    FIXME("(%p, %p, %p, %p)\n", obj, tags, attrs, probs);
    if (probs) *probs = NULL;
    return MAPI_E_NO_SUPPORT;
}

HRESULT WINAPI GetAttribIMsgOnIStg(LPVOID obj, LPSPropTagArray tags, LPVOID *attrs)
{
    FIXME("(%p, %p, %p)\n", obj, tags, attrs);
    if (attrs) *attrs = NULL;
    return MAPI_E_NO_SUPPORT;
}

HRESULT WINAPI OpenTnefStream(LPVOID support, LPSTREAM stream, LPSTR name, ULONG flags,
        LPMESSAGE msg, WORD key, LPVOID *tnef)
{
    FIXME("(%p, %p, %s, %#lx, %p, %u, %p)\n", support, stream, debugstr_a(name), flags, msg, key, tnef);
    if (tnef) *tnef = NULL;
    return MAPI_E_NO_SUPPORT;
}

HRESULT WINAPI OpenTnefStreamEx(LPVOID support, LPSTREAM stream, LPSTR name, ULONG flags,
        LPMESSAGE msg, WORD key, LPADRBOOK adrbook, LPVOID *tnef)
{
    FIXME("(%p, %p, %s, %#lx, %p, %u, %p, %p)\n", support, stream, debugstr_a(name), flags, msg, key, adrbook, tnef);
    if (tnef) *tnef = NULL;
    return MAPI_E_NO_SUPPORT;
}

HRESULT WINAPI GetTnefStreamCodepage(LPSTREAM stream, ULONG *codepage, ULONG *sub_codepage)
{
    FIXME("(%p, %p, %p)\n", stream, codepage, sub_codepage);
    if (!stream || !codepage) return MAPI_E_INVALID_PARAMETER;
    *codepage = CP_ACP;
    if (sub_codepage) *sub_codepage = 0;
    return MAPI_E_NO_SUPPORT;
}

HRESULT WINAPI RTFSync(LPMESSAGE msg, ULONG flags, BOOL *updated)
{
    FIXME("(%p, %#lx, %p)\n", msg, flags, updated);
    if (updated) *updated = FALSE;
    if (!msg) return MAPI_E_INVALID_PARAMETER;
    return S_OK;
}

HRESULT WINAPI MAPIOpenFormMgr(LPMAPISESSION session, LPVOID *mgr)
{
    FIXME("(%p, %p)\n", session, mgr);
    if (!mgr) return MAPI_E_INVALID_PARAMETER;
    *mgr = NULL;
    return MAPI_E_NO_SUPPORT;
}

HRESULT WINAPI LaunchWizard(HWND hwnd, ULONG flags, LPCSTR *services, ULONG max_name, LPSTR profile)
{
    FIXME("(%p, %#lx, %p, %lu, %p)\n", hwnd, flags, services, max_name, profile);
    return MAPI_E_NO_SUPPORT;
}

SCODE WINAPI ScMAPIXFromSMAPI(LHANDLE smapi_sess, ULONG flags, LPCIID iface, LPMAPISESSION *mapix_sess)
{
    FIXME("(%Ix, %#lx, %s, %p)\n", (ULONG_PTR)smapi_sess, flags, debugstr_guid(iface), mapix_sess);
    if (mapix_sess) *mapix_sess = NULL;
    return MAPI_E_NO_SUPPORT;
}

HRESULT WINAPI HrGetOmiProvidersFlags(DWORD arg1, DWORD *flags)
{
    FIXME("(%#lx, %p)\n", arg1, flags);
    if (!flags) return E_INVALIDARG;
    *flags = 0;
    return S_OK;
}

HRESULT WINAPI HrSetOmiProvidersFlagsInvalid(DWORD arg1)
{
    FIXME("(%#lx)\n", arg1);
    return S_OK;
}

HRESULT WINAPI GetOutlookVersion(void)
{
    TRACE("()\n");
    return (HRESULT)0x80000402;
}

HRESULT WINAPI FixMAPI(void)
{
    TRACE("()\n");
    return S_OK;
}

/**************************************************************************
 *  CMC 1.0 exports
 */
#define CMC_SUCCESS          0
#define CMC_E_NOT_SUPPORTED  26

ULONG WINAPI cmc_act_on(ULONG session, void *msg_ref, ULONG op, ULONG flags, ULONG ui_id, void *ext)
{
    FIXME("(%lu, %p, %lu, %#lx, %lu, %p)\n", session, msg_ref, op, flags, ui_id, ext);
    return CMC_E_NOT_SUPPORTED;
}

ULONG WINAPI cmc_free(void *mem)
{
    TRACE("(%p)\n", mem);
    if (mem) MAPIFreeBuffer(mem);
    return CMC_SUCCESS;
}

ULONG WINAPI cmc_list(ULONG session, const char *msg_type, ULONG flags, void *seed,
        ULONG *count, ULONG ui_id, void **result, void *ext)
{
    FIXME("(%lu, %s, %#lx, %p, %p, %lu, %p, %p)\n", session, debugstr_a(msg_type), flags, seed, count, ui_id, result, ext);
    if (count) *count = 0;
    if (result) *result = NULL;
    return CMC_E_NOT_SUPPORTED;
}

ULONG WINAPI cmc_logoff(ULONG session, ULONG ui_id, ULONG flags, void *ext)
{
    FIXME("(%lu, %lu, %#lx, %p)\n", session, ui_id, flags, ext);
    return CMC_E_NOT_SUPPORTED;
}

ULONG WINAPI cmc_logon(const char *service, const char *user, const char *password,
        const char *charset, ULONG ui_id, ULONG caller_ver, ULONG flags, ULONG *session, void *ext)
{
    FIXME("(%s, %s, %p, %s, %lu, %lu, %#lx, %p, %p)\n", debugstr_a(service), debugstr_a(user),
            password, debugstr_a(charset), ui_id, caller_ver, flags, session, ext);
    if (session) *session = 0;
    return CMC_E_NOT_SUPPORTED;
}

ULONG WINAPI cmc_look_up(ULONG session, void *recip_in, ULONG flags, ULONG ui_id,
        ULONG *count, void **recip_out, void *ext)
{
    FIXME("(%lu, %p, %#lx, %lu, %p, %p, %p)\n", session, recip_in, flags, ui_id, count, recip_out, ext);
    if (count) *count = 0;
    if (recip_out) *recip_out = NULL;
    return CMC_E_NOT_SUPPORTED;
}

ULONG WINAPI cmc_read(ULONG session, void *msg_ref, ULONG flags, void **msg_out, ULONG ui_id, void *ext)
{
    FIXME("(%lu, %p, %#lx, %p, %lu, %p)\n", session, msg_ref, flags, msg_out, ui_id, ext);
    if (msg_out) *msg_out = NULL;
    return CMC_E_NOT_SUPPORTED;
}

ULONG WINAPI cmc_send(ULONG session, void *msg, ULONG flags, ULONG ui_id, void *ext)
{
    FIXME("(%lu, %p, %#lx, %lu, %p)\n", session, msg, flags, ui_id, ext);
    return CMC_E_NOT_SUPPORTED;
}

ULONG WINAPI cmc_send_documents(const char *recip_addr, const char *subject, const char *note,
        ULONG flags, const char *file_paths, const char *file_names, const char *delim, ULONG ui_id)
{
    FIXME("(%s, %s, %s, %#lx, %s, %s, %s, %lu)\n", debugstr_a(recip_addr), debugstr_a(subject),
            debugstr_a(note), flags, debugstr_a(file_paths), debugstr_a(file_names), debugstr_a(delim), ui_id);
    return CMC_E_NOT_SUPPORTED;
}
