/*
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

#ifndef __corewindow_h__
#define __corewindow_h__

#include <unknwn.h>
#include <windef.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef __ICoreWindowInterop_FWD_DEFINED__
#define __ICoreWindowInterop_FWD_DEFINED__
typedef interface ICoreWindowInterop ICoreWindowInterop;
#endif

#ifndef __ICoreWindowInterop_INTERFACE_DEFINED__
#define __ICoreWindowInterop_INTERFACE_DEFINED__

DEFINE_GUID(IID_ICoreWindowInterop, 0x45d64a29, 0xa63e, 0x4cb6, 0xb4, 0x98, 0x57, 0x81, 0xd2, 0x98, 0xcb, 0x4f);

#if defined(__cplusplus) && !defined(CINTERFACE)
MIDL_INTERFACE("45d64a29-a63e-4cb6-b498-5781d298cb4f")
ICoreWindowInterop : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE get_WindowHandle(HWND *hwnd) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_MessageHandled(boolean value) = 0;
};
#ifdef __CRT_UUID_DECL
__CRT_UUID_DECL(ICoreWindowInterop, 0x45d64a29, 0xa63e, 0x4cb6, 0xb4, 0x98, 0x57, 0x81, 0xd2, 0x98, 0xcb, 0x4f)
#endif
#else
typedef struct ICoreWindowInteropVtbl
{
    BEGIN_INTERFACE

    HRESULT (STDMETHODCALLTYPE *QueryInterface)(
        ICoreWindowInterop *This,
        REFIID riid,
        void **ppvObject);

    ULONG (STDMETHODCALLTYPE *AddRef)(
        ICoreWindowInterop *This);

    ULONG (STDMETHODCALLTYPE *Release)(
        ICoreWindowInterop *This);

    HRESULT (STDMETHODCALLTYPE *get_WindowHandle)(
        ICoreWindowInterop *This,
        HWND *hwnd);

    HRESULT (STDMETHODCALLTYPE *put_MessageHandled)(
        ICoreWindowInterop *This,
        boolean value);

    END_INTERFACE
} ICoreWindowInteropVtbl;

interface ICoreWindowInterop
{
    CONST_VTBL ICoreWindowInteropVtbl *lpVtbl;
};

#ifdef COBJMACROS
#define ICoreWindowInterop_QueryInterface(This, riid, ppvObject) (This)->lpVtbl->QueryInterface(This, riid, ppvObject)
#define ICoreWindowInterop_AddRef(This) (This)->lpVtbl->AddRef(This)
#define ICoreWindowInterop_Release(This) (This)->lpVtbl->Release(This)
#define ICoreWindowInterop_get_WindowHandle(This, hwnd) (This)->lpVtbl->get_WindowHandle(This, hwnd)
#define ICoreWindowInterop_put_MessageHandled(This, value) (This)->lpVtbl->put_MessageHandled(This, value)
#endif
#endif

#endif /* __ICoreWindowInterop_INTERFACE_DEFINED__ */

#ifdef __cplusplus
}
#endif

#endif /* __corewindow_h__ */
