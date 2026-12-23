/* WinRT Windows.UI Implementation
 *
 * Copyright (C) 2023 Mohamad Al-Jaf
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

#include "private.h"
#include "initguid.h"
#include "weakref.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ui);

#ifndef SPI_GETMESSAGEDURATION
#define SPI_GETMESSAGEDURATION 0x2016
#endif

struct uisettings_handler_entry
{
    struct list entry;
    EventRegistrationToken token;
    IUnknown *handler;
};

struct uisettings
{
    IUISettings IUISettings_iface;
    IUISettings2 IUISettings2_iface;
    IUISettings3 IUISettings3_iface;
    IUISettings4 IUISettings4_iface;
    IUISettings5 IUISettings5_iface;
    IUISettings6 IUISettings6_iface;
    struct weak_reference_source weak_reference_source;
    SRWLOCK lock;
    struct list event_handlers;
    LONG64 next_token;
};

static inline struct uisettings *impl_from_IUISettings( IUISettings *iface )
{
    return CONTAINING_RECORD( iface, struct uisettings, IUISettings_iface );
}

static HRESULT WINAPI uisettings_QueryInterface( IUISettings *iface, REFIID iid, void **out )
{
    struct uisettings *impl = impl_from_IUISettings( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    *out = NULL;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUISettings ))
    {
        *out = &impl->IUISettings_iface;
    }
    else if (IsEqualGUID( iid, &IID_IUISettings2 ))
    {
        *out = &impl->IUISettings2_iface;
    }
    else if (IsEqualGUID( iid, &IID_IUISettings3 ))
    {
        *out = &impl->IUISettings3_iface;
    }
    else if (IsEqualGUID( iid, &IID_IUISettings4 ))
    {
        *out = &impl->IUISettings4_iface;
    }
    else if (IsEqualGUID( iid, &IID_IUISettings5 ))
    {
        *out = &impl->IUISettings5_iface;
    }
    else if (IsEqualGUID( iid, &IID_IUISettings6 ))
    {
        *out = &impl->IUISettings6_iface;
    }
    else if (IsEqualGUID( iid, &IID_IWeakReferenceSource ))
    {
        *out = &impl->weak_reference_source.IWeakReferenceSource_iface;
    }

    if (!*out)
    {
        FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
        return E_NOINTERFACE;
    }

    IUnknown_AddRef( (IUnknown*)*out );
    return S_OK;
}

static ULONG WINAPI uisettings_AddRef( IUISettings *iface )
{
    struct uisettings *impl = impl_from_IUISettings( iface );
    ULONG ref = weak_reference_strong_add_ref( &impl->weak_reference_source );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT uisettings_add_event_handler( struct uisettings *impl, IUnknown *handler,
                                             EventRegistrationToken *cookie )
{
    struct uisettings_handler_entry *e;

    if (!handler || !cookie) return E_INVALIDARG;
    cookie->value = 0;

    if (!(e = calloc( 1, sizeof(*e) ))) return E_OUTOFMEMORY;
    e->token.value = InterlockedIncrement64( &impl->next_token );
    e->handler = handler;
    IUnknown_AddRef( handler );

    AcquireSRWLockExclusive( &impl->lock );
    list_add_tail( &impl->event_handlers, &e->entry );
    ReleaseSRWLockExclusive( &impl->lock );

    *cookie = e->token;
    return S_OK;
}

static HRESULT uisettings_remove_event_handler( struct uisettings *impl, EventRegistrationToken cookie )
{
    struct uisettings_handler_entry *e, *found = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    LIST_FOR_EACH_ENTRY( e, &impl->event_handlers, struct uisettings_handler_entry, entry )
    {
        if (e->token.value == cookie.value)
        {
            list_remove( &e->entry );
            found = e;
            break;
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );

    if (found)
    {
        if (found->handler) IUnknown_Release( found->handler );
        free( found );
    }
    return S_OK;
}

static ULONG WINAPI uisettings_Release( IUISettings *iface )
{
    struct uisettings *impl = impl_from_IUISettings( iface );
    ULONG ref = weak_reference_strong_release( &impl->weak_reference_source );

    TRACE( "iface %p, ref %lu.\n", iface, ref );

    if (!ref)
    {
        struct uisettings_handler_entry *e, *next;
        LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->event_handlers, struct uisettings_handler_entry, entry )
        {
            list_remove( &e->entry );
            if (e->handler) IUnknown_Release( e->handler );
            free( e );
        }
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI uisettings_GetIids( IUISettings *iface, ULONG *iid_count, IID **iids )
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( 6 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IUISettings;
    arr[1] = IID_IUISettings2;
    arr[2] = IID_IUISettings3;
    arr[3] = IID_IUISettings4;
    arr[4] = IID_IUISettings5;
    arr[5] = IID_IUISettings6;
    *iid_count = 6;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI uisettings_GetRuntimeClassName( IUISettings *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ViewManagement_UISettings,
                                wcslen( RuntimeClass_Windows_UI_ViewManagement_UISettings ),
                                class_name );
}

static HRESULT WINAPI uisettings_GetTrustLevel( IUISettings *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI uisettings_get_HandPreference( IUISettings *iface, enum HandPreference *value )
{
    BOOL right_drop = FALSE;

    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    if (SystemParametersInfoW( SPI_GETMENUDROPALIGNMENT, 0, &right_drop, 0 ) && right_drop)
        *value = HandPreference_LeftHanded;
    else
        *value = HandPreference_RightHanded;
    return S_OK;
}

static HRESULT WINAPI uisettings_get_CursorSize( IUISettings *iface, struct Size *value )
{
    int cx, cy;

    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    cx = GetSystemMetrics( SM_CXCURSOR );
    cy = GetSystemMetrics( SM_CYCURSOR );
    value->Width = cx > 0 ? (FLOAT)cx : 32.0f;
    value->Height = cy > 0 ? (FLOAT)cy : 32.0f;
    return S_OK;
}

static HRESULT WINAPI uisettings_get_ScrollBarSize( IUISettings *iface, struct Size *value )
{
    int cx, cy;

    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    cx = GetSystemMetrics( SM_CXVSCROLL );
    cy = GetSystemMetrics( SM_CYHSCROLL );
    value->Width = cx > 0 ? (FLOAT)cx : 17.0f;
    value->Height = cy > 0 ? (FLOAT)cy : 17.0f;
    return S_OK;
}

static HRESULT WINAPI uisettings_get_ScrollBarArrowSize( IUISettings *iface, struct Size *value )
{
    int cx, cy;

    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    cx = GetSystemMetrics( SM_CXHSCROLL );
    cy = GetSystemMetrics( SM_CYVSCROLL );
    value->Width = cx > 0 ? (FLOAT)cx : 17.0f;
    value->Height = cy > 0 ? (FLOAT)cy : 17.0f;
    return S_OK;
}

static HRESULT WINAPI uisettings_get_ScrollBarThumbBoxSize( IUISettings *iface, struct Size *value )
{
    int cx, cy;

    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    cx = GetSystemMetrics( SM_CXHTHUMB );
    cy = GetSystemMetrics( SM_CYVTHUMB );
    value->Width = cx > 0 ? (FLOAT)cx : 17.0f;
    value->Height = cy > 0 ? (FLOAT)cy : 17.0f;
    return S_OK;
}

static HRESULT WINAPI uisettings_get_MessageDuration( IUISettings *iface, UINT32 *value )
{
    DWORD duration = 5;

    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    if (!SystemParametersInfoW( SPI_GETMESSAGEDURATION, 0, &duration, 0 ) || !duration)
        duration = 5;
    *value = duration;
    return S_OK;
}

static HRESULT WINAPI uisettings_get_AnimationsEnabled( IUISettings *iface, boolean *value )
{
    BOOL enabled, ret;

    TRACE( "iface %p, value %p.\n", iface, value );

    ret = SystemParametersInfoW( SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0 );
    if (!ret) return E_FAIL;

    *value = !!enabled;
    return S_OK;
}

static HRESULT WINAPI uisettings_get_CaretBrowsingEnabled( IUISettings *iface, boolean *value )
{
    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI uisettings_get_CaretBlinkRate( IUISettings *iface, UINT32 *value )
{
    UINT rate;

    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    rate = GetCaretBlinkTime();
    *value = rate ? rate : 530;
    return S_OK;
}

static HRESULT WINAPI uisettings_get_CaretWidth( IUISettings *iface, UINT32 *value )
{
    DWORD width = 1;

    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    if (!SystemParametersInfoW( SPI_GETCARETWIDTH, 0, &width, 0 ) || !width)
        width = 1;
    *value = width;
    return S_OK;
}

static HRESULT WINAPI uisettings_get_DoubleClickTime( IUISettings *iface, UINT32 *value )
{
    UINT dct;

    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    dct = GetDoubleClickTime();
    *value = dct ? dct : 500;
    return S_OK;
}

static HRESULT WINAPI uisettings_get_MouseHoverTime( IUISettings *iface, UINT32 *value )
{
    DWORD mht = 400;

    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_INVALIDARG;
    if (!SystemParametersInfoW( SPI_GETMOUSEHOVERTIME, 0, &mht, 0 ) || !mht)
        mht = 400;
    *value = mht;
    return S_OK;
}

static void colorref_to_winui_color( COLORREF colorref, Color *color )
{
    color->A = 255;
    color->R = GetRValue( colorref );
    color->G = GetGValue( colorref );
    color->B = GetBValue( colorref );
}

static HRESULT WINAPI uisettings_UIElementColor( IUISettings *iface, enum UIElementType element, struct Color *value )
{
    TRACE( "iface %p, element %d value %p.\n", iface, element, value );

    switch (element)
    {
#define X( element_type, syscolor_index )                                \
    case element_type:                                                   \
        colorref_to_winui_color( GetSysColor( syscolor_index ), value ); \
        break;

    X( UIElementType_ActiveCaption, COLOR_ACTIVECAPTION )
    X( UIElementType_Background, COLOR_BACKGROUND )
    X( UIElementType_ButtonFace, COLOR_BTNFACE )
    X( UIElementType_ButtonText, COLOR_BTNTEXT )
    X( UIElementType_CaptionText, COLOR_CAPTIONTEXT )
    X( UIElementType_GrayText, COLOR_GRAYTEXT )
    X( UIElementType_Highlight, COLOR_HIGHLIGHT )
    X( UIElementType_HighlightText, COLOR_HIGHLIGHTTEXT )
    X( UIElementType_Hotlight, COLOR_HOTLIGHT )
    X( UIElementType_InactiveCaption, COLOR_INACTIVECAPTION )
    X( UIElementType_InactiveCaptionText, COLOR_INACTIVECAPTIONTEXT )
    X( UIElementType_Window, COLOR_WINDOW )
    X( UIElementType_WindowText, COLOR_WINDOWTEXT )

#undef X
    default:
        memset( value, 0, sizeof(*value) );
        break;
    }

    return S_OK;
}

static const struct IUISettingsVtbl uisettings_vtbl =
{
    uisettings_QueryInterface,
    uisettings_AddRef,
    uisettings_Release,

    /* IInspectable methods */
    uisettings_GetIids,
    uisettings_GetRuntimeClassName,
    uisettings_GetTrustLevel,

    /* IUISettings methods */
    uisettings_get_HandPreference,
    uisettings_get_CursorSize,
    uisettings_get_ScrollBarSize,
    uisettings_get_ScrollBarArrowSize,
    uisettings_get_ScrollBarThumbBoxSize,
    uisettings_get_MessageDuration,
    uisettings_get_AnimationsEnabled,
    uisettings_get_CaretBrowsingEnabled,
    uisettings_get_CaretBlinkRate,
    uisettings_get_CaretWidth,
    uisettings_get_DoubleClickTime,
    uisettings_get_MouseHoverTime,
    uisettings_UIElementColor
};

DEFINE_IINSPECTABLE( uisettings2, IUISettings2, struct uisettings, IUISettings_iface );

static HRESULT WINAPI uisettings2_get_TextScaleFactor( IUISettings2 *iface, DOUBLE *value )
{
    FIXME( "iface %p, value %p stub!\n", iface, value );
    *value = 1.0;
    return S_OK;
}

static HRESULT WINAPI uisettings2_add_TextScaleFactorChanged( IUISettings2 *iface, ITypedEventHandler_UISettings_IInspectable *handler,
        EventRegistrationToken *cookie )
{
    struct uisettings *impl = impl_from_IUISettings2( iface );
    TRACE( "iface %p, handler %p, cookie %p.\n", iface, handler, cookie );
    return uisettings_add_event_handler( impl, (IUnknown *)handler, cookie );
}

static HRESULT WINAPI uisettings2_remove_TextScaleFactorChanged( IUISettings2 *iface, EventRegistrationToken cookie )
{
    struct uisettings *impl = impl_from_IUISettings2( iface );
    TRACE( "iface %p, cookie %#I64x.\n", iface, cookie.value );
    return uisettings_remove_event_handler( impl, cookie );
}

static const struct IUISettings2Vtbl uisettings2_vtbl =
{
    uisettings2_QueryInterface,
    uisettings2_AddRef,
    uisettings2_Release,

    /* IInspectable methods */
    uisettings2_GetIids,
    uisettings2_GetRuntimeClassName,
    uisettings2_GetTrustLevel,

    /* IUISettings2 methods */
    uisettings2_get_TextScaleFactor,
    uisettings2_add_TextScaleFactorChanged,
    uisettings2_remove_TextScaleFactorChanged
};

DEFINE_IINSPECTABLE( uisettings3, IUISettings3, struct uisettings, IUISettings_iface );

static DWORD get_app_theme(void)
{
    static const WCHAR *subkey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    static const WCHAR *name = L"AppsUseLightTheme";
    static const HKEY root = HKEY_CURRENT_USER;
    DWORD ret = 0, len = sizeof(ret), type;
    HKEY hkey;

    if (RegOpenKeyExW( root, subkey, 0, KEY_QUERY_VALUE, &hkey )) return 1;
    if (RegQueryValueExW( hkey, name, NULL, &type, (BYTE *)&ret, &len ) || type != REG_DWORD) ret = 1;
    RegCloseKey( hkey );
    return ret;
}

static DWORD initialize_accent_palette( HKEY hkey, DWORD offset )
{
    DWORD palette[7] = { 0x00ffd8a6, 0x00edb976, 0x00e39c42, 0x00d77800, 0x009e5a00, 0x00754200, 0x00422600 };
    DWORD len = sizeof(palette);

    RegSetValueExW( hkey, L"AccentPalette", 0, REG_BINARY, (const BYTE *)&palette, len );
    return palette[offset];
}

static void dword_to_color( DWORD color, Color *out )
{
    out->R = color & 0xFF;
    out->G = (color >> 8) & 0xFF;
    out->B = (color >> 16) & 0xFF;
    out->A = 0xFF;
}

static void get_accent_palette_color( DWORD offset, Color *out )
{
    DWORD palette[7];
    DWORD ret = 0, len = sizeof(palette), type;
    HKEY hkey;

    if (!RegCreateKeyW( HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", &hkey ))
    {
        if (RegQueryValueExW( hkey, L"AccentPalette", NULL, &type, (BYTE *)&palette, &len ) || type != REG_BINARY)
            ret = initialize_accent_palette( hkey, offset );
        else
            ret = palette[offset];
        RegCloseKey( hkey );
    }
    dword_to_color( ret, out );
}

static void set_color_value( BYTE a, BYTE r, BYTE g, BYTE b, Color *out )
{
    out->A = a;
    out->R = r;
    out->G = g;
    out->B = b;
}

static HRESULT WINAPI uisettings3_GetColorValue( IUISettings3 *iface, UIColorType type, Color *value )
{
    DWORD theme;

    TRACE( "iface %p, type %d, value %p.\n", iface, type, value );

    switch (type)
    {
    case UIColorType_Foreground:
        theme = get_app_theme();
        set_color_value( 255, theme ? 0 : 255, theme ? 0 : 255, theme ? 0 : 255, value );
        break;
    case UIColorType_Background:
        theme = get_app_theme();
        set_color_value( 255, theme ? 255 : 0, theme ? 255 : 0, theme ? 255 : 0, value );
        break;
    case UIColorType_Accent:
        get_accent_palette_color( 3, value );
        break;
    case UIColorType_AccentDark1:
        get_accent_palette_color( 4, value );
        break;
    case UIColorType_AccentDark2:
        get_accent_palette_color( 5, value );
        break;
    case UIColorType_AccentDark3:
        get_accent_palette_color( 6, value );
        break;
    case UIColorType_AccentLight1:
        get_accent_palette_color( 2, value );
        break;
    case UIColorType_AccentLight2:
        get_accent_palette_color( 1, value );
        break;
    case UIColorType_AccentLight3:
        get_accent_palette_color( 0, value );
        break;
    case UIColorType_Complement:
        theme = get_app_theme();
        set_color_value( 255, theme ? 255 : 0, theme ? 255 : 0, theme ? 255 : 0, value );
        break;
    default:
        FIXME( "type %d not implemented.\n", type );
        return E_INVALIDARG;
    }

    TRACE( "Returning value.A = %d, value.R = %d, value.G = %d, value.B = %d\n", value->A, value->R, value->G, value->B );
    return S_OK;
}

static HRESULT WINAPI uisettings3_add_ColorValuesChanged( IUISettings3 *iface, ITypedEventHandler_UISettings_IInspectable *handler, EventRegistrationToken *cookie )
{
    struct uisettings *impl = impl_from_IUISettings3( iface );
    TRACE( "iface %p, handler %p, cookie %p.\n", iface, handler, cookie );
    return uisettings_add_event_handler( impl, (IUnknown *)handler, cookie );
}

static HRESULT WINAPI uisettings3_remove_ColorValuesChanged( IUISettings3 *iface, EventRegistrationToken cookie )
{
    struct uisettings *impl = impl_from_IUISettings3( iface );
    TRACE( "iface %p, cookie %#I64x.\n", iface, cookie.value );
    return uisettings_remove_event_handler( impl, cookie );
}

static const struct IUISettings3Vtbl uisettings3_vtbl =
{
    uisettings3_QueryInterface,
    uisettings3_AddRef,
    uisettings3_Release,
    /* IInspectable methods */
    uisettings3_GetIids,
    uisettings3_GetRuntimeClassName,
    uisettings3_GetTrustLevel,
    /* IUISettings3 methods */
    uisettings3_GetColorValue,
    uisettings3_add_ColorValuesChanged,
    uisettings3_remove_ColorValuesChanged,
};

DEFINE_IINSPECTABLE( uisettings4, IUISettings4, struct uisettings, IUISettings_iface );

static HRESULT WINAPI uisettings4_get_AdvancedEffectsEnabled( IUISettings4 *iface, boolean *value )
{
    FIXME( "iface %p, value %p stub!.\n", iface, value );
    *value = TRUE;
    return S_OK;
}

static HRESULT WINAPI uisettings4_add_AdvancedEffectsEnabledChanged( IUISettings4 *iface, ITypedEventHandler_UISettings_IInspectable *handler, EventRegistrationToken *cookie )
{
    struct uisettings *impl = impl_from_IUISettings4( iface );
    TRACE( "iface %p, handler %p, cookie %p.\n", iface, handler, cookie );
    return uisettings_add_event_handler( impl, (IUnknown *)handler, cookie );
}

static HRESULT WINAPI uisettings4_remove_AdvancedEffectsEnabledChanged( IUISettings4 *iface, EventRegistrationToken cookie )
{
    struct uisettings *impl = impl_from_IUISettings4( iface );
    TRACE( "iface %p, cookie %#I64x.\n", iface, cookie.value );
    return uisettings_remove_event_handler( impl, cookie );
}

static const struct IUISettings4Vtbl uisettings4_vtbl =
{
    uisettings4_QueryInterface,
    uisettings4_AddRef,
    uisettings4_Release,
    /* IInspectable methods */
    uisettings4_GetIids,
    uisettings4_GetRuntimeClassName,
    uisettings4_GetTrustLevel,
    /* IUISettings4 methods */
    uisettings4_get_AdvancedEffectsEnabled,
    uisettings4_add_AdvancedEffectsEnabledChanged,
    uisettings4_remove_AdvancedEffectsEnabledChanged,
};

DEFINE_IINSPECTABLE( uisettings5, IUISettings5, struct uisettings, IUISettings_iface );

static HRESULT WINAPI uisettings5_get_AutoHideScrollBars( IUISettings5 *iface, boolean *value )
{
    FIXME( "iface %p, value %p stub!.\n", iface, value );
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI uisettings5_add_AutoHideScrollBarsChanged( IUISettings5 *iface, ITypedEventHandler_UISettings_UISettingsAutoHideScrollBarsChangedEventArgs *handler,
                                                                 EventRegistrationToken *cookie )
{
    struct uisettings *impl = impl_from_IUISettings5( iface );
    TRACE( "iface %p, handler %p, cookie %p.\n", iface, handler, cookie );
    return uisettings_add_event_handler( impl, (IUnknown *)handler, cookie );
}

static HRESULT WINAPI uisettings5_remove_AutoHideScrollBarsChanged( IUISettings5 *iface, EventRegistrationToken cookie )
{
    struct uisettings *impl = impl_from_IUISettings5( iface );
    TRACE( "iface %p, cookie %#I64x.\n", iface, cookie.value );
    return uisettings_remove_event_handler( impl, cookie );
}

static const struct IUISettings5Vtbl uisettings5_vtbl =
{
    uisettings5_QueryInterface,
    uisettings5_AddRef,
    uisettings5_Release,
    /* IInspectable methods */
    uisettings5_GetIids,
    uisettings5_GetRuntimeClassName,
    uisettings5_GetTrustLevel,
    /* IUISettings5 methods */
    uisettings5_get_AutoHideScrollBars,
    uisettings5_add_AutoHideScrollBarsChanged,
    uisettings5_remove_AutoHideScrollBarsChanged,
};

DEFINE_IINSPECTABLE( uisettings6, IUISettings6, struct uisettings, IUISettings_iface );

static HRESULT WINAPI uisettings6_add_AnimationsEnabledChanged( IUISettings6 *iface,
        ITypedEventHandler_UISettings_UISettingsAnimationsEnabledChangedEventArgs *handler,
        EventRegistrationToken *cookie )
{
    struct uisettings *impl = impl_from_IUISettings6( iface );
    TRACE( "iface %p, handler %p, cookie %p.\n", iface, handler, cookie );
    return uisettings_add_event_handler( impl, (IUnknown *)handler, cookie );
}

static HRESULT WINAPI uisettings6_remove_AnimationsEnabledChanged( IUISettings6 *iface, EventRegistrationToken cookie )
{
    struct uisettings *impl = impl_from_IUISettings6( iface );
    TRACE( "iface %p, cookie %#I64x.\n", iface, cookie.value );
    return uisettings_remove_event_handler( impl, cookie );
}

static HRESULT WINAPI uisettings6_add_MessageDurationChanged( IUISettings6 *iface,
        ITypedEventHandler_UISettings_UISettingsMessageDurationChangedEventArgs *handler,
        EventRegistrationToken *cookie )
{
    struct uisettings *impl = impl_from_IUISettings6( iface );
    TRACE( "iface %p, handler %p, cookie %p.\n", iface, handler, cookie );
    return uisettings_add_event_handler( impl, (IUnknown *)handler, cookie );
}

static HRESULT WINAPI uisettings6_remove_MessageDurationChanged( IUISettings6 *iface, EventRegistrationToken cookie )
{
    struct uisettings *impl = impl_from_IUISettings6( iface );
    TRACE( "iface %p, cookie %#I64x.\n", iface, cookie.value );
    return uisettings_remove_event_handler( impl, cookie );
}

static const struct IUISettings6Vtbl uisettings6_vtbl =
{
    uisettings6_QueryInterface,
    uisettings6_AddRef,
    uisettings6_Release,
    /* IInspectable methods */
    uisettings6_GetIids,
    uisettings6_GetRuntimeClassName,
    uisettings6_GetTrustLevel,
    /* IUISettings6 methods */
    uisettings6_add_AnimationsEnabledChanged,
    uisettings6_remove_AnimationsEnabledChanged,
    uisettings6_add_MessageDurationChanged,
    uisettings6_remove_MessageDurationChanged,
};

struct uisettings_statics
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static inline struct uisettings_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct uisettings_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct uisettings_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct uisettings_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct uisettings_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    IID *arr;
    if (!iid_count || !iids) return E_INVALIDARG;
    if (!(arr = CoTaskMemAlloc( sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IActivationFactory;
    *iid_count = 1;
    *iids = arr;
    return S_OK;
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_ViewManagement_UISettings,
                                wcslen( RuntimeClass_Windows_UI_ViewManagement_UISettings ),
                                class_name );
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    struct uisettings *impl;
    HRESULT hr;

    TRACE( "iface %p, instance %p.\n", iface, instance );

    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        *instance = NULL;
        return E_OUTOFMEMORY;
    }

    impl->IUISettings_iface.lpVtbl = &uisettings_vtbl;
    impl->IUISettings2_iface.lpVtbl = &uisettings2_vtbl;
    impl->IUISettings3_iface.lpVtbl = &uisettings3_vtbl;
    impl->IUISettings4_iface.lpVtbl = &uisettings4_vtbl;
    impl->IUISettings5_iface.lpVtbl = &uisettings5_vtbl;
    impl->IUISettings6_iface.lpVtbl = &uisettings6_vtbl;
    InitializeSRWLock( &impl->lock );
    list_init( &impl->event_handlers );
    impl->next_token = 0;

    if (FAILED(hr = weak_reference_source_init( &impl->weak_reference_source,
                                                (IUnknown *)&impl->IUISettings_iface )))
    {
        *instance = NULL;
        free( impl );
        return hr;
    }

    *instance = (IInspectable *)&impl->IUISettings5_iface;
    return S_OK;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    /* IInspectable methods */
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    /* IActivationFactory methods */
    factory_ActivateInstance,
};

static struct uisettings_statics uisettings_statics =
{
    {&factory_vtbl},
    1,
};

IActivationFactory *uisettings_factory = &uisettings_statics.IActivationFactory_iface;
