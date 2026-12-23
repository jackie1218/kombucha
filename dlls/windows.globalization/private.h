/* WinRT Windows.Globalization implementation
 *
 * Copyright 2021 Rémi Bernon for CodeWeavers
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

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winuser.h"
#include "appmodel.h"

#define COBJMACROS
#include "winstring.h"
#include "objbase.h"
#include "activation.h"
#include "bcp47langs.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Foundation_Numerics
#include "windows.foundation.h"

#define WIDL_using_Windows_Globalization
#define WIDL_using_Windows_Globalization_DateTimeFormatting
#define WIDL_using_Windows_Globalization_NumberFormatting
#define WIDL_using_Windows_System
#define WIDL_using_Windows_System_UserProfile
#include "windows.globalization.h"
#include "windows.globalization.datetimeformatting.h"
#include "windows.globalization.numberformatting.h"
#include "windows.system.userprofile.h"

#include "wine/debug.h"
#include "wine/list.h"

/* Imports from winlangdb.dll */
HRESULT WINAPI Bcp47GetLocalizedName(HSTRING bcp47_tag, HSTRING *localized_name);
HRESULT WINAPI Bcp47GetNativeName(HSTRING bcp47_tag, HSTRING *native_name);

/*
 * Local declarations for Windows.System.UserProfile.GlobalizationPreferences
 * extension interfaces (Statics2, Statics3, GlobalizationPreferencesForUser)
 * since include/windows.system.userprofile.idl is outside this track's paths.
 */

/* {fcce85f1-4300-4cd0-9cac-1a8e7b7e18f4} */
static const IID local_IID_IGlobalizationPreferencesStatics2 =
    { 0xfcce85f1, 0x4300, 0x4cd0, { 0x9c, 0xac, 0x1a, 0x8e, 0x7b, 0x7e, 0x18, 0xf4 } };

/* {1e059733-35f5-40d8-b9e8-aef3ef856fce} */
static const IID local_IID_IGlobalizationPreferencesStatics3 =
    { 0x1e059733, 0x35f5, 0x40d8, { 0xb9, 0xe8, 0xae, 0xf3, 0xef, 0x85, 0x6f, 0xce } };

/* {150f0795-4f6e-40ba-a010-e27d81bda7f5} */
static const IID local_IID_IGlobalizationPreferencesForUser =
    { 0x150f0795, 0x4f6e, 0x40ba, { 0xa0, 0x10, 0xe2, 0x7d, 0x81, 0xbd, 0xa7, 0xf5 } };

typedef struct IGlobalizationPreferencesForUser IGlobalizationPreferencesForUser;
typedef struct IGlobalizationPreferencesStatics2 IGlobalizationPreferencesStatics2;
typedef struct IGlobalizationPreferencesStatics3 IGlobalizationPreferencesStatics3;

typedef struct IGlobalizationPreferencesForUserVtbl
{
    HRESULT (WINAPI *QueryInterface)(IGlobalizationPreferencesForUser *iface, REFIID riid, void **ppv);
    ULONG   (WINAPI *AddRef)(IGlobalizationPreferencesForUser *iface);
    ULONG   (WINAPI *Release)(IGlobalizationPreferencesForUser *iface);
    HRESULT (WINAPI *GetIids)(IGlobalizationPreferencesForUser *iface, ULONG *iid_count, IID **iids);
    HRESULT (WINAPI *GetRuntimeClassName)(IGlobalizationPreferencesForUser *iface, HSTRING *class_name);
    HRESULT (WINAPI *GetTrustLevel)(IGlobalizationPreferencesForUser *iface, TrustLevel *trust_level);
    HRESULT (WINAPI *get_User)(IGlobalizationPreferencesForUser *iface, IUser **value);
    HRESULT (WINAPI *get_Calendars)(IGlobalizationPreferencesForUser *iface, IVectorView_HSTRING **value);
    HRESULT (WINAPI *get_Clocks)(IGlobalizationPreferencesForUser *iface, IVectorView_HSTRING **value);
    HRESULT (WINAPI *get_Currencies)(IGlobalizationPreferencesForUser *iface, IVectorView_HSTRING **value);
    HRESULT (WINAPI *get_Languages)(IGlobalizationPreferencesForUser *iface, IVectorView_HSTRING **value);
    HRESULT (WINAPI *get_HomeGeographicRegion)(IGlobalizationPreferencesForUser *iface, HSTRING *value);
    HRESULT (WINAPI *get_WeekStartsOn)(IGlobalizationPreferencesForUser *iface, enum DayOfWeek *value);
} IGlobalizationPreferencesForUserVtbl;

struct IGlobalizationPreferencesForUser
{
    const IGlobalizationPreferencesForUserVtbl *lpVtbl;
};

typedef struct IGlobalizationPreferencesStatics2Vtbl
{
    HRESULT (WINAPI *QueryInterface)(IGlobalizationPreferencesStatics2 *iface, REFIID riid, void **ppv);
    ULONG   (WINAPI *AddRef)(IGlobalizationPreferencesStatics2 *iface);
    ULONG   (WINAPI *Release)(IGlobalizationPreferencesStatics2 *iface);
    HRESULT (WINAPI *GetIids)(IGlobalizationPreferencesStatics2 *iface, ULONG *iid_count, IID **iids);
    HRESULT (WINAPI *GetRuntimeClassName)(IGlobalizationPreferencesStatics2 *iface, HSTRING *class_name);
    HRESULT (WINAPI *GetTrustLevel)(IGlobalizationPreferencesStatics2 *iface, TrustLevel *trust_level);
    HRESULT (WINAPI *TrySetHomeGeographicRegion)(IGlobalizationPreferencesStatics2 *iface, HSTRING region, boolean *result);
    HRESULT (WINAPI *TrySetLanguages)(IGlobalizationPreferencesStatics2 *iface, IIterable_HSTRING *languages, boolean *result);
} IGlobalizationPreferencesStatics2Vtbl;

struct IGlobalizationPreferencesStatics2
{
    const IGlobalizationPreferencesStatics2Vtbl *lpVtbl;
};

typedef struct IGlobalizationPreferencesStatics3Vtbl
{
    HRESULT (WINAPI *QueryInterface)(IGlobalizationPreferencesStatics3 *iface, REFIID riid, void **ppv);
    ULONG   (WINAPI *AddRef)(IGlobalizationPreferencesStatics3 *iface);
    ULONG   (WINAPI *Release)(IGlobalizationPreferencesStatics3 *iface);
    HRESULT (WINAPI *GetIids)(IGlobalizationPreferencesStatics3 *iface, ULONG *iid_count, IID **iids);
    HRESULT (WINAPI *GetRuntimeClassName)(IGlobalizationPreferencesStatics3 *iface, HSTRING *class_name);
    HRESULT (WINAPI *GetTrustLevel)(IGlobalizationPreferencesStatics3 *iface, TrustLevel *trust_level);
    HRESULT (WINAPI *GetForUser)(IGlobalizationPreferencesStatics3 *iface, IUser *user, IGlobalizationPreferencesForUser **result);
} IGlobalizationPreferencesStatics3Vtbl;

struct IGlobalizationPreferencesStatics3
{
    const IGlobalizationPreferencesStatics3Vtbl *lpVtbl;
};

/* Shared helpers in main.c */
HRESULT glob_alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids);
HRESULT hstring_vector_create(HSTRING *values, SIZE_T count, IVectorView_HSTRING **out);
HRESULT hstring_mutable_vector_create(HSTRING *values, SIZE_T count, IVector_HSTRING **out);

/* Factories */
extern IActivationFactory *geographic_region_factory;
extern IActivationFactory *calendar_factory;
extern IActivationFactory *calendar_identifiers_factory;
extern IActivationFactory *clock_identifiers_factory;
extern IActivationFactory *currency_identifiers_factory;
extern IActivationFactory *numeral_system_identifiers_factory;
extern IActivationFactory *currency_amount_factory;
extern IActivationFactory *datetime_formatter_factory;
extern IActivationFactory *decimal_formatter_factory;
extern IActivationFactory *percent_formatter_factory;
extern IActivationFactory *permille_formatter_factory;
extern IActivationFactory *currency_formatter_factory;
extern IActivationFactory *significant_digits_rounder_factory;
extern IActivationFactory *increment_rounder_factory;
extern IActivationFactory *numeral_system_translator_factory;
extern IActivationFactory *language_font_group_factory;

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
