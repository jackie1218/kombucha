/* CryptoWinRT Implementation
 *
 * Copyright (C) 2022 Mohamad Al-Jaf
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

#ifndef __WINE_CRYPTOWINRT_PRIVATE_H
#define __WINE_CRYPTOWINRT_PRIVATE_H

#include <stdarg.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winstring.h"

#include "activation.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_Security_Credentials
#define WIDL_using_Windows_Security_Cryptography
#define WIDL_using_Windows_Security_Cryptography_Core
#include "windows.foundation.h"
#include "windows.storage.streams.h"
#include "windows.security.credentials.h"
#include "windows.security.cryptography.h"
#include "windows.security.cryptography.core.h"

#include "async_private.h"

extern IActivationFactory *credentials_activation_factory;
extern IActivationFactory *hash_algorithm_names_factory;
extern IActivationFactory *hash_algorithm_provider_factory;
extern IActivationFactory *mac_algorithm_names_factory;
extern IActivationFactory *mac_algorithm_provider_factory;
extern IActivationFactory *symmetric_algorithm_names_factory;
extern IActivationFactory *symmetric_key_provider_factory;
extern IActivationFactory *asymmetric_algorithm_names_factory;
extern IActivationFactory *asymmetric_key_provider_factory;
extern IActivationFactory *kdf_algorithm_names_factory;
extern IActivationFactory *kdf_algorithm_provider_factory;
extern IActivationFactory *kdf_parameters_factory;
extern IActivationFactory *ecc_curve_names_factory;
extern IActivationFactory *cryptographic_engine_factory;

extern HRESULT crypto_buffer_create( UINT32 capacity, UINT32 length, const BYTE *data, IBuffer **out );
extern HRESULT crypto_buffer_get_bytes( IBuffer *buffer, const BYTE **data, UINT32 *length );

extern HRESULT async_operation_boolean_create( IUnknown *invoker, IUnknown *param, async_operation_callback callback,
                                               IAsyncOperation_boolean **out );
extern HRESULT async_operation_buffer_create( IBuffer *result_buffer, HRESULT result_hr,
                                              IAsyncOperation_IBuffer **out );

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
#define DEFINE_IINSPECTABLE_OUTER( pfx, iface_type, impl_type, outer_iface )                       \
    DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from_##iface_type, iface_type##_iface, impl->outer_iface )

#endif
