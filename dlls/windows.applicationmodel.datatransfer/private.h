/*
 * WinRT Windows.ApplicationModel.DataTransfer Implementation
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

#ifndef __WINE_WINDOWS_APPLICATIONMODEL_DATATRANSFER_PRIVATE_H
#define __WINE_WINDOWS_APPLICATIONMODEL_DATATRANSFER_PRIVATE_H

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winerror.h"
#include "winstring.h"
#include "objbase.h"
#include "roapi.h"
#include "activation.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Security_EnterpriseData
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_UI
#define WIDL_using_Windows_ApplicationModel_DataTransfer
#include "windows.foundation.h"
#include "windows.security.enterprisedata.h"
#include "windows.storage.h"
#include "windows.storage.streams.h"
#include "windows.ui.h"
#include "windows.applicationmodel.datatransfer.h"

#ifndef RO_E_CLOSED
#define RO_E_CLOSED ((HRESULT)0x80000013)
#endif

#ifndef E_ILLEGAL_DELEGATE_ASSIGNMENT
#define E_ILLEGAL_DELEGATE_ASSIGNMENT ((HRESULT)0x80000018)
#endif

#ifndef E_ILLEGAL_METHOD_CALL
#define E_ILLEGAL_METHOD_CALL ((HRESULT)0x8000000E)
#endif

#ifndef E_BOUNDS
#define E_BOUNDS ((HRESULT)0x8000000B)
#endif

extern LONG dt_module_ref;

extern IActivationFactory *clipboard_factory;
extern IActivationFactory *clipboard_content_options_factory;
extern IActivationFactory *data_package_factory;
extern IActivationFactory *standard_data_formats_factory;
extern IActivationFactory *html_format_helper_factory;

/* Standard format constants */
#define DT_FMT_TEXT              L"Text"
#define DT_FMT_URI               L"UniformResourceIdentifier"
#define DT_FMT_HTML              L"HTML Format"
#define DT_FMT_RTF               L"Rich Text Format"
#define DT_FMT_BITMAP            L"Bitmap"
#define DT_FMT_STORAGE_ITEMS     L"Shell IDList Array"
#define DT_FMT_WEBLINK           L"UniformResourceLocatorW"
#define DT_FMT_APPLINK           L"ApplicationLink"
#define DT_FMT_USER_ACTIVITY     L"UserActivityJsonArray"

/* Shared helpers in main.c */
HRESULT dt_alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids);
HRESULT dt_create_hstring_from_wstr(const WCHAR *str, HSTRING *out);
HRESULT dt_dup_hstring(HSTRING src, HSTRING *out);
HRESULT dt_box_hstring(HSTRING value, IInspectable **out);
HRESULT dt_unbox_hstring(IInspectable *obj, HSTRING *out);

/* Shared collection helpers in main.c */
HRESULT dt_create_hstring_vector(IVector_HSTRING **out);
HRESULT dt_create_hstring_vector_view(const HSTRING *items, UINT32 count, IVectorView_HSTRING **out);
HRESULT dt_create_storage_item_vector_view(IStorageItem *const *items, UINT32 count,
                                           IVectorView_IStorageItem **out);
HRESULT dt_create_history_item_vector_view(IVectorView_ClipboardHistoryItem **out);

/* Completed IAsyncOperation helpers in main.c */
HRESULT dt_create_async_op_hstring(HRESULT hr_res, HSTRING value,
                                   IAsyncOperation_HSTRING **out);
HRESULT dt_create_async_op_inspectable(HRESULT hr_res, IInspectable *value,
                                       IAsyncOperation_IInspectable **out);
HRESULT dt_create_async_op_uri(HRESULT hr_res, IUriRuntimeClass *value,
                               IAsyncOperation_Uri **out);
HRESULT dt_create_async_op_stream_ref(HRESULT hr_res, IRandomAccessStreamReference *value,
                                      IAsyncOperation_RandomAccessStreamReference **out);
HRESULT dt_create_async_op_storage_items(HRESULT hr_res, IVectorView_IStorageItem *value,
                                         IAsyncOperation_IVectorView_IStorageItem **out);
HRESULT dt_create_async_op_resource_map(HRESULT hr_res,
                                        IMapView_HSTRING_RandomAccessStreamReference *value,
                                        IAsyncOperation_IMapView_HSTRING_RandomAccessStreamReference **out);
HRESULT dt_create_async_op_protection_policy(HRESULT hr_res,
                                             ProtectionPolicyEvaluationResult value,
                                             IAsyncOperation_ProtectionPolicyEvaluationResult **out);
HRESULT dt_create_async_op_clipboard_history(HRESULT hr_res,
                                             IClipboardHistoryItemsResult *value,
                                             IAsyncOperation_ClipboardHistoryItemsResult **out);

/* DataPackage helpers in datapackage.c */
HRESULT dt_data_package_create(IDataPackage **out);
HRESULT dt_data_package_materialize_providers(IDataPackage *pkg);
HRESULT dt_data_package_extract_text(IDataPackage *pkg, HSTRING *out);
HRESULT dt_data_package_extract_html(IDataPackage *pkg, HSTRING *out);
HRESULT dt_data_package_extract_rtf(IDataPackage *pkg, HSTRING *out);
void dt_data_package_notify_destroyed(IDataPackage *pkg);

#define DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from, iface_mem, expr )             \
    static inline impl_type *impl_from( iface_type *iface )                                        \
    {                                                                                              \
        return CONTAINING_RECORD( iface, impl_type, iface_mem );                                   \
    }                                                                                              \
    static HRESULT WINAPI pfx##_QueryInterface( iface_type *iface, REFIID iid, void **out )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_QueryInterface( (IInspectable *)(expr), iid, out );                    \
    }                                                                                              \
    static ULONG WINAPI pfx##_AddRef( iface_type *iface )                                          \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_AddRef( (IInspectable *)(expr) );                                      \
    }                                                                                              \
    static ULONG WINAPI pfx##_Release( iface_type *iface )                                         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_Release( (IInspectable *)(expr) );                                     \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetIids( iface_type *iface, ULONG *iid_count, IID **iids )         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetIids( (IInspectable *)(expr), iid_count, iids );                    \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetRuntimeClassName( iface_type *iface, HSTRING *class_name )      \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetRuntimeClassName( (IInspectable *)(expr), class_name );             \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetTrustLevel( iface_type *iface, TrustLevel *trust_level )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetTrustLevel( (IInspectable *)(expr), trust_level );                  \
    }
#define DEFINE_IINSPECTABLE( pfx, iface_type, impl_type, base_iface )                              \
    DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from_##iface_type, iface_type##_iface, &impl->base_iface )

#endif
