/*
 * MSCTF IME bridge and Win11 TF_* APIs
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

#define COBJMACROS

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "ole2.h"
#include "msctf.h"
#include "inputscope.h"
#include "wine/debug.h"

#include "msctf_internal.h"

WINE_DEFAULT_DEBUG_CHANNEL(msctf);

static DWORD floating_status;

/***********************************************************************
 *              CtfIme* / CtfNotifyIME (MSCTF.@)
 */

HRESULT WINAPI CtfImeAssociateFocus(HANDLE himc, BOOL associate, HWND hwnd)
{
    FIXME("(%p, %d, %p): stub\n", himc, associate, hwnd);
    return S_OK;
}

BOOL WINAPI CtfImeConfigure(HKL hkl, HWND hwnd, DWORD mode, void *data)
{
    FIXME("(%p, %p, %#lx, %p): stub\n", hkl, hwnd, mode, data);
    return FALSE;
}

DWORD WINAPI CtfImeConversionList(HANDLE himc, const WCHAR *src, void *dst, DWORD buf_len, UINT flag)
{
    TRACE("(%p, %s, %p, %lu, %#x)\n", himc, debugstr_w(src), dst, buf_len, flag);
    return 0;
}

HRESULT WINAPI CtfImeCreateInputContext(HANDLE himc)
{
    FIXME("(%p): stub\n", himc);
    return S_OK;
}

HRESULT WINAPI CtfImeCreateThreadMgr(BOOL create, DWORD flags)
{
    FIXME("(%d, %#lx): stub\n", create, flags);
    return S_OK;
}

BOOL WINAPI CtfImeDestroy(UINT reserved)
{
    TRACE("(%#x)\n", reserved);
    return TRUE;
}

HRESULT WINAPI CtfImeDestroyInputContext(HANDLE himc)
{
    FIXME("(%p): stub\n", himc);
    return S_OK;
}

HRESULT WINAPI CtfImeDestroyThreadMgr(void)
{
    FIXME("(): stub\n");
    return S_OK;
}

LRESULT WINAPI CtfImeDispatchDefImeMessage(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    TRACE("(%p, %#x, %#Ix, %#Ix)\n", hwnd, msg, wparam, lparam);
    return 0;
}

UINT WINAPI CtfImeEnumRegisterWord(void *enum_proc, const WCHAR *reading, DWORD style, const WCHAR *str, void *data)
{
    TRACE("(%p, %s, %#lx, %s, %p)\n", enum_proc, debugstr_w(reading), style, debugstr_w(str), data);
    return 0;
}

LRESULT WINAPI CtfImeEscape(HANDLE himc, UINT subfunc, void *data)
{
    TRACE("(%p, %#x, %p)\n", himc, subfunc, data);
    return 0;
}

LRESULT WINAPI CtfImeEscapeEx(HANDLE himc, UINT subfunc, void *data, HKL hkl)
{
    FIXME("(%p, %#x, %p, %p): stub\n", himc, subfunc, data, hkl);
    return 0;
}

HRESULT WINAPI CtfImeGetGuidAtom(HANDLE himc, BYTE attr, TfGuidAtom *atom)
{
    FIXME("(%p, %#x, %p): stub\n", himc, attr, atom);
    if (!atom) return E_INVALIDARG;
    *atom = 0;
    return S_OK;
}

UINT WINAPI CtfImeGetRegisterWordStyle(UINT item_count, void *style_buf)
{
    TRACE("(%u, %p)\n", item_count, style_buf);
    return 0;
}

BOOL WINAPI CtfImeInquire(void *ime_info, WCHAR *wnd_class, const WCHAR *options)
{
    TRACE("(%p, %p, %s)\n", ime_info, wnd_class, debugstr_w(options));
    return FALSE;
}

BOOL WINAPI CtfImeInquireExW(void *ime_info, WCHAR *wnd_class, DWORD sys_info_flags, HKL hkl)
{
    FIXME("(%p, %p, %#lx, %p): stub\n", ime_info, wnd_class, sys_info_flags, hkl);
    return FALSE;
}

BOOL WINAPI CtfImeIsGuidMapEnable(HANDLE himc)
{
    TRACE("(%p)\n", himc);
    return FALSE;
}

BOOL WINAPI CtfImeIsIME(HKL hkl)
{
    TRACE("(%p)\n", hkl);
    return ((DWORD_PTR)hkl & 0xf0000000) == 0xe0000000;
}

BOOL WINAPI CtfImeProcessCicHotkey(HANDLE himc, UINT vkey, LPARAM lparam)
{
    TRACE("(%p, %#x, %#Ix)\n", himc, vkey, lparam);
    return FALSE;
}

BOOL WINAPI CtfImeProcessKey(HANDLE himc, UINT vkey, LPARAM lparam, const BYTE *key_state)
{
    TRACE("(%p, %#x, %#Ix, %p)\n", himc, vkey, lparam, key_state);
    return FALSE;
}

BOOL WINAPI CtfImeRegisterWord(const WCHAR *reading, DWORD style, const WCHAR *str)
{
    TRACE("(%s, %#lx, %s)\n", debugstr_w(reading), style, debugstr_w(str));
    return FALSE;
}

BOOL WINAPI CtfImeSelect(HANDLE himc, BOOL select)
{
    TRACE("(%p, %d)\n", himc, select);
    return FALSE;
}

BOOL WINAPI CtfImeSelectEx(HANDLE himc, BOOL select, HKL hkl)
{
    FIXME("(%p, %d, %p): stub\n", himc, select, hkl);
    return TRUE;
}

BOOL WINAPI CtfImeSetActiveContext(HANDLE himc, BOOL flag)
{
    TRACE("(%p, %d)\n", himc, flag);
    return TRUE;
}

BOOL WINAPI CtfImeSetCompositionString(HANDLE himc, DWORD index, const void *comp, DWORD comp_len,
        const void *read, DWORD read_len)
{
    FIXME("(%p, %#lx, %p, %lu, %p, %lu): stub\n", himc, index, comp, comp_len, read, read_len);
    return FALSE;
}

HRESULT WINAPI CtfImeSetFocus(HANDLE himc, BOOL focus)
{
    FIXME("(%p, %d): stub\n", himc, focus);
    return S_OK;
}

UINT WINAPI CtfImeToAsciiEx(UINT vkey, UINT scan_code, const BYTE *key_state, void *trans_msg_list,
        UINT state, HANDLE himc)
{
    TRACE("(%#x, %#x, %p, %p, %#x, %p)\n", vkey, scan_code, key_state, trans_msg_list, state, himc);
    return 0;
}

BOOL WINAPI CtfImeUnregisterWord(const WCHAR *reading, DWORD style, const WCHAR *str)
{
    TRACE("(%s, %#lx, %s)\n", debugstr_w(reading), style, debugstr_w(str));
    return FALSE;
}

BOOL WINAPI CtfNotifyIME(HANDLE himc, DWORD action, DWORD index, DWORD value)
{
    TRACE("(%p, %#lx, %#lx, %#lx)\n", himc, action, index, value);
    return FALSE;
}

/***********************************************************************
 *              InputScope & Win11 Modern Input APIs (MSCTF.@)
 */

HRESULT WINAPI SetInputScopeXML(HWND hwnd, WCHAR *xml)
{
    FIXME("(%p, %s): stub\n", hwnd, debugstr_w(xml));
    return S_OK;
}

HRESULT WINAPI SetInputScopes2(HWND hwnd, const InputScope *scopes, UINT count,
        IEnumString *enum_string, WCHAR *regexp, WCHAR *srgs)
{
    FIXME("(%p, %p, %u, %p, %s, %s): stub\n", hwnd, scopes, count, enum_string,
            debugstr_w(regexp), debugstr_w(srgs));
    return S_OK;
}

HRESULT WINAPI GetHandwritingStrokeIdForPointer(UINT32 pointer_id, UINT64 *stroke_id)
{
    FIXME("(%u, %p): stub\n", pointer_id, stroke_id);
    if (!stroke_id) return E_INVALIDARG;
    *stroke_id = 0;
    return E_NOTIMPL;
}

const WCHAR * WINAPI GetLogonUserSid(void)
{
    TRACE("()\n");
    return NULL;
}

BOOL WINAPI HasDeferredInputForCoreDispatcher(void)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI InputFocusMonitorCreate(void *arg, void **out_monitor)
{
    FIXME("(%p, %p): stub\n", arg, out_monitor);
    if (!out_monitor) return E_INVALIDARG;
    *out_monitor = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI RegisterHandwritingInputRoutingCallback(void *callback)
{
    FIXME("(%p): stub\n", callback);
    return E_NOTIMPL;
}

HRESULT WINAPI TextInputClientWrapperCreate(void *arg, void **out_wrapper)
{
    FIXME("(%p, %p): stub\n", arg, out_wrapper);
    if (!out_wrapper) return E_INVALIDARG;
    *out_wrapper = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *              TF_* APIs (MSCTF.@)
 */

HRESULT WINAPI TF_CUASAppFix(const char *name)
{
    TRACE("(%s)\n", debugstr_a(name));
    if (!name) return E_INVALIDARG;
    return S_OK;
}

BOOL WINAPI TF_CanUninitialize(void)
{
    ITfThreadMgrEx *tm = TlsGetValue(tlsIndex);
    TRACE("() tm=%p\n", tm);
    return tm == NULL;
}

BOOL WINAPI TF_CleanUpPrivateMessages(DWORD thread_id)
{
    TRACE("(%#lx)\n", thread_id);
    return TRUE;
}

HRESULT WINAPI TF_CreateCategoryMgr(ITfCategoryMgr **ppcat)
{
    TRACE("(%p)\n", ppcat);
    if (!ppcat) return E_INVALIDARG;
    *ppcat = NULL;
    return CategoryMgr_Constructor(NULL, (IUnknown **)ppcat);
}

HANDLE WINAPI TF_CreateCicLoadMutex(void)
{
    TRACE("()\n");
    return CreateMutexW(NULL, FALSE, L"MSCTF.CicLoadMutex");
}

HANDLE WINAPI TF_CreateCicLoadWinStaMutex(void)
{
    TRACE("()\n");
    return CreateMutexW(NULL, FALSE, L"MSCTF.CicLoadWinStaMutex");
}

HRESULT WINAPI TF_CreateDisplayAttributeMgr(ITfDisplayAttributeMgr **ppdam)
{
    TRACE("(%p)\n", ppdam);
    if (!ppdam) return E_INVALIDARG;
    *ppdam = NULL;
    return DisplayAttributeMgr_Constructor(NULL, (IUnknown **)ppdam);
}

DWORD WINAPI TF_GetAppCompatFlags(void)
{
    TRACE("()\n");
    return 0;
}

HKL WINAPI TF_GetCompatibleKeyboardLayout(HKL hkl)
{
    TRACE("(%p)\n", hkl);
    return hkl ? hkl : GetKeyboardLayout(0);
}

HRESULT WINAPI TF_GetGlobalCompartment(ITfCompartmentMgr **ppcm)
{
    HRESULT hr;

    TRACE("(%p)\n", ppcm);
    if (!ppcm) return E_INVALIDARG;
    *ppcm = NULL;

    if (!globalCompartmentMgr)
    {
        hr = CompartmentMgr_Constructor(NULL, &IID_ITfCompartmentMgr, (IUnknown **)&globalCompartmentMgr);
        if (FAILED(hr)) return hr;
    }

    ITfCompartmentMgr_AddRef(globalCompartmentMgr);
    *ppcm = globalCompartmentMgr;
    return S_OK;
}

DWORD WINAPI TF_GetInitSystemFlags(void)
{
    TRACE("()\n");
    return 0;
}

HRESULT WINAPI TF_GetInputScope(HWND hwnd, ITfInputScope **out_scope)
{
    FIXME("(%p, %p): stub\n", hwnd, out_scope);
    if (!out_scope) return E_INVALIDARG;
    *out_scope = NULL;
    if (!IsWindow(hwnd)) return E_INVALIDARG;
    return E_FAIL;
}

HRESULT WINAPI TF_GetShowFloatingStatus(DWORD *status)
{
    TRACE("(%p)\n", status);
    if (!status) return E_INVALIDARG;
    *status = floating_status;
    return S_OK;
}

BOOL WINAPI TF_GetThreadFlags(DWORD thread_id, DWORD *flags1, DWORD *flags2, DWORD *flags3)
{
    TRACE("(%#lx, %p, %p, %p)\n", thread_id, flags1, flags2, flags3);
    if (flags1) *flags1 = 0;
    if (flags2) *flags2 = 0;
    if (flags3) *flags3 = 0;
    return FALSE;
}

HRESULT WINAPI TF_InitSystem(DWORD flags, ITfThreadMgr **pptim, void *reserved1, void *reserved2)
{
    FIXME("(%#lx, %p, %p, %p): stub\n", flags, pptim, reserved1, reserved2);
    if (pptim) *pptim = NULL;
    return S_OK;
}

BOOL WINAPI TF_IsCtfmonRunning(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI TF_IsLanguageBarEnabled(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI TF_IsThreadWithFlags(DWORD flags)
{
    TRACE("(%#lx)\n", flags);
    return FALSE;
}

BOOL WINAPI TF_MapCompatibleHKL(const GUID *guid, HKL *hkl, void *reserved)
{
    TRACE("(%s, %p, %p)\n", debugstr_guid(guid), hkl, reserved);
    return FALSE;
}

BOOL WINAPI TF_MapCompatibleKeyboardTip(void *arg1, void *arg2, void *arg3)
{
    TRACE("(%p, %p, %p)\n", arg1, arg2, arg3);
    return FALSE;
}

HRESULT WINAPI TF_Notify(UINT msg, WPARAM wparam, LPARAM lparam)
{
    TRACE("(%#x, %#Ix, %#Ix)\n", msg, wparam, lparam);
    return S_OK;
}

HRESULT WINAPI TF_PostAllThreadMsg(WPARAM wparam, LPARAM lparam)
{
    TRACE("(%#Ix, %#Ix)\n", wparam, lparam);
    return S_OK;
}

HRESULT WINAPI TF_RunInputCPL(void)
{
    FIXME("(): stub\n");
    return E_FAIL;
}

HRESULT WINAPI TF_SendLangBandMsg(HWND hwnd, DWORD flags)
{
    TRACE("(%p, %#lx)\n", hwnd, flags);
    return S_OK;
}

HRESULT WINAPI TF_SetDefaultRemoteKeyboardLayout(void *arg1, void *arg2)
{
    FIXME("(%p, %p): stub\n", arg1, arg2);
    return S_OK;
}

HRESULT WINAPI TF_SetShowFloatingStatus(DWORD status, DWORD flags)
{
    TRACE("(%#lx, %#lx)\n", status, flags);
    floating_status = status;
    return S_OK;
}

BOOL WINAPI TF_SetThreadFlags(DWORD thread_id, DWORD flags)
{
    TRACE("(%#lx, %#lx)\n", thread_id, flags);
    return FALSE;
}

HRESULT WINAPI TF_UninitSystem(void)
{
    TRACE("()\n");
    return S_OK;
}

BOOL WINAPI TF_WaitForInitialized(DWORD timeout)
{
    TRACE("(%lu)\n", timeout);
    return TRUE;
}
