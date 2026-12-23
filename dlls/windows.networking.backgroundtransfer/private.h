/* WinRT Windows.Networking.BackgroundTransfer Implementation
 *
 * Copyright 2026 Kombucha contributors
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

#ifndef __WINE_WINDOWS_NETWORKING_BACKGROUNDTRANSFER_PRIVATE_H
#define __WINE_WINDOWS_NETWORKING_BACKGROUNDTRANSFER_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winhttp.h"
#include "winstring.h"
#include "objbase.h"
#include "activation.h"
#include "roapi.h"
#include "roerrorapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_ApplicationModel_Background
#define WIDL_using_Windows_Security_Credentials
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_UI_Notifications
#define WIDL_using_Windows_Web
#define WIDL_using_Windows_Networking_BackgroundTransfer
#include "robuffer.h"
#include "windows.foundation.h"
#include "windows.applicationmodel.background.h"
#include "windows.security.credentials.h"
#include "windows.storage.h"
#include "windows.storage.streams.h"
#include "windows.ui.notifications.h"
#include "windows.web.h"
#include "windows.networking.backgroundtransfer.h"

#include "wine/debug.h"
#include "wine/list.h"

#ifndef E_BOUNDS
#define E_BOUNDS ((HRESULT)0x8000000B)
#endif
#ifndef E_ILLEGAL_METHOD_CALL
#define E_ILLEGAL_METHOD_CALL ((HRESULT)0x8000000E)
#endif
#ifndef E_ILLEGAL_DELEGATE_ASSIGNMENT
#define E_ILLEGAL_DELEGATE_ASSIGNMENT ((HRESULT)0x80000018)
#endif

extern const GUID IID_IReferenceTracker_bg;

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

/* Common helpers (main.c) */
HRESULT bg_query_ftm( IUnknown **ftm, IUnknown *outer, REFIID iid, void **out );
HRESULT bg_make_hstring( const WCHAR *str, HSTRING *out );
HRESULT bg_copy_iids( const IID *list, ULONG count, ULONG *iid_count, IID **iids );
WebErrorStatus bg_map_hresult_to_web_error( INT32 hr );
HRESULT bg_map_winhttp_error( DWORD err );

/* Async & collection helpers (async.c) */
struct bg_async_prog;
typedef void (*bg_async_work_fn)( struct bg_async_prog *op, void *ctx );
typedef void (*bg_async_cancel_fn)( void *ctx );
typedef void (*bg_async_free_ctx_fn)( void *ctx );

HRESULT bg_async_op_completed_iface( REFIID op_iid, const WCHAR *class_name,
        HRESULT hr, IUnknown *res, void **out );
HRESULT bg_async_prog_start( REFIID op_iid, const WCHAR *class_name,
        bg_async_work_fn work_fn, bg_async_cancel_fn cancel_fn,
        bg_async_free_ctx_fn free_ctx_fn, void *ctx, void **out );
HRESULT bg_async_prog_completed_iface( REFIID op_iid, const WCHAR *class_name,
        HRESULT hr, IUnknown *res, void **out );
BOOL bg_async_prog_is_canceled( struct bg_async_prog *op );
void bg_async_prog_report_iface( struct bg_async_prog *op, IInspectable *progress_obj );
void bg_async_prog_complete_iface( struct bg_async_prog *op, HRESULT hr, IUnknown *res );

HRESULT bg_download_vec_view_create( IDownloadOperation * const *items, UINT32 count,
        IVectorView_DownloadOperation **out );
HRESULT bg_upload_vec_view_create( IUploadOperation * const *items, UINT32 count,
        IVectorView_UploadOperation **out );
HRESULT bg_header_map_view_create( WCHAR **keys, WCHAR **vals, UINT32 count,
        IMapView_HSTRING_HSTRING **out );
HRESULT bg_unconstrained_result_create( boolean is_unconstrained,
        IUnconstrainedTransferRequestResult **out );

/* Activation factories */
extern IActivationFactory *bg_downloader_factory;
extern IActivationFactory *bg_transfer_group_factory;
extern IActivationFactory *bg_transfer_error_factory;
extern IActivationFactory *bg_completion_group_factory;
extern IActivationFactory *bg_content_part_factory;
extern IActivationFactory *bg_uploader_factory;
extern IActivationFactory *bg_content_prefetcher_factory;

#endif /* __WINE_WINDOWS_NETWORKING_BACKGROUNDTRANSFER_PRIVATE_H */
