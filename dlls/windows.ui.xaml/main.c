/* WinRT Windows.UI.Xaml Entry Points & Factory Dispatch
 *
 * Copyright (C) 2025 Mohamad Al-Jaf
 * Copyright (C) 2026 Kombucha contributors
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

#include "initguid.h"
#include "private.h"
#include "robuffer.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

/* ============================================================================
 * Wave 2B Extension Registries (Factory Providers & Render Backend)
 * ============================================================================ */
#define MAX_FACTORY_PROVIDERS 16
static xaml_factory_provider_fn g_factory_providers[MAX_FACTORY_PROVIDERS];
static UINT32 g_factory_provider_count = 0;

static const struct xaml_render_backend *g_render_backend = NULL;
static IXamlMetadataProvider *g_override_metadata_provider = NULL;

HRESULT xaml_register_factory_provider( xaml_factory_provider_fn provider )
{
    UINT32 i;
    if (!provider) return E_INVALIDARG;
    for (i = 0; i < g_factory_provider_count; i++)
        if (g_factory_providers[i] == provider) return S_OK;
    if (g_factory_provider_count >= MAX_FACTORY_PROVIDERS) return E_OUTOFMEMORY;
    g_factory_providers[g_factory_provider_count++] = provider;
    return S_OK;
}

void xaml_register_render_backend( const struct xaml_render_backend *backend )
{
    g_render_backend = backend;
}

const struct xaml_render_backend *xaml_get_render_backend( void )
{
    return g_render_backend;
}

IXamlMetadataProvider *xaml_get_global_metadata_provider( void )
{
    return g_override_metadata_provider;
}

void xaml_set_global_metadata_provider( IXamlMetadataProvider *provider )
{
    if (g_override_metadata_provider)
        IXamlMetadataProvider_Release( g_override_metadata_provider );
    g_override_metadata_provider = provider;
    if (provider)
        IXamlMetadataProvider_AddRef( provider );
}

/* ============================================================================
 * Core Activation Factory Dispatch Table
 * ============================================================================ */
struct xaml_factory_entry
{
    const WCHAR *class_name;
    IActivationFactory **factory;
};

static const struct xaml_factory_entry core_factories[] =
{
    /* Windows.UI & Windows.UI.Text */
    { RuntimeClass_Windows_UI_ColorHelper,                              &color_helper_factory },
    { RuntimeClass_Windows_UI_Colors,                                   &colors_factory },
    { RuntimeClass_Windows_UI_Text_FontWeights,                         &font_weights_factory },

    /* Windows.UI.Xaml Core */
    { RuntimeClass_Windows_UI_Xaml_Application,                         &application_factory },
    { RuntimeClass_Windows_UI_Xaml_Window,                              &window_factory },
    { RuntimeClass_Windows_UI_Xaml_DispatcherTimer,                     &dispatcher_timer_factory },
    { RuntimeClass_Windows_UI_Xaml_DependencyObject,                    &dependency_object_factory },
    { RuntimeClass_Windows_UI_Xaml_DependencyObjectCollection,          &dependency_object_collection_factory },
    { RuntimeClass_Windows_UI_Xaml_DependencyProperty,                  &dependency_property_factory },
    { RuntimeClass_Windows_UI_Xaml_PropertyMetadata,                    &property_metadata_factory },
    { RuntimeClass_Windows_UI_Xaml_PropertyPath,                        &property_path_factory },
    { RuntimeClass_Windows_UI_Xaml_TargetPropertyPath,                  &target_property_path_factory },
    { RuntimeClass_Windows_UI_Xaml_ResourceDictionary,                  &resource_dictionary_factory },
    { RuntimeClass_Windows_UI_Xaml_Style,                               &style_factory },
    { RuntimeClass_Windows_UI_Xaml_SetterBase,                          &setter_base_factory },
    { RuntimeClass_Windows_UI_Xaml_Setter,                              &setter_factory },
    { RuntimeClass_Windows_UI_Xaml_SetterBaseCollection,                &setter_base_collection_factory },
    { RuntimeClass_Windows_UI_Xaml_FrameworkTemplate,                   &framework_template_factory },
    { RuntimeClass_Windows_UI_Xaml_DataTemplate,                        &data_template_factory },
    { RuntimeClass_Windows_UI_Xaml_Controls_ControlTemplate,            &control_template_factory },
    { RuntimeClass_Windows_UI_Xaml_DataTemplateKey,                     &data_template_key_factory },
    { RuntimeClass_Windows_UI_Xaml_VisualStateManager,                  &visual_state_manager_factory },
    { RuntimeClass_Windows_UI_Xaml_VisualStateGroup,                    &visual_state_group_factory },
    { RuntimeClass_Windows_UI_Xaml_VisualState,                         &visual_state_factory },
    { RuntimeClass_Windows_UI_Xaml_VisualTransition,                    &visual_transition_factory },
    { RuntimeClass_Windows_UI_Xaml_StateTriggerBase,                    &state_trigger_base_factory },
    { RuntimeClass_Windows_UI_Xaml_StateTrigger,                        &state_trigger_factory },
    { RuntimeClass_Windows_UI_Xaml_AdaptiveTrigger,                     &adaptive_trigger_factory },
    { RuntimeClass_Windows_UI_Xaml_ColorPaletteResources,               &color_palette_resources_factory },
    { RuntimeClass_Windows_UI_Xaml_UIElement,                           &uielement_factory },
    { RuntimeClass_Windows_UI_Xaml_FrameworkElement,                    &framework_element_factory },
    { RuntimeClass_Windows_UI_Xaml_RoutedEventArgs,                     &routed_event_args_factory },
    { RuntimeClass_Windows_UI_Xaml_XamlRoot,                            &xaml_root_factory },

    /* Value Type Helpers */
    { RuntimeClass_Windows_UI_Xaml_CornerRadiusHelper,                  &corner_radius_helper_factory },
    { RuntimeClass_Windows_UI_Xaml_ThicknessHelper,                     &thickness_helper_factory },
    { RuntimeClass_Windows_UI_Xaml_GridLengthHelper,                    &grid_length_helper_factory },
    { RuntimeClass_Windows_UI_Xaml_DurationHelper,                      &duration_helper_factory },
    { RuntimeClass_Windows_UI_Xaml_RectHelper,                          &rect_helper_factory },
    { RuntimeClass_Windows_UI_Xaml_PointHelper,                         &point_helper_factory },
    { RuntimeClass_Windows_UI_Xaml_SizeHelper,                          &size_helper_factory },

    /* Windows.UI.Xaml.Data & Interop */
    { RuntimeClass_Windows_UI_Xaml_Data_BindingBase,                    &binding_base_factory },
    { RuntimeClass_Windows_UI_Xaml_Data_Binding,                        &binding_factory },
    { RuntimeClass_Windows_UI_Xaml_Data_BindingOperations,              &binding_operations_factory },
    { RuntimeClass_Windows_UI_Xaml_Data_RelativeSource,                 &relative_source_factory },
    { RuntimeClass_Windows_UI_Xaml_Data_CollectionViewSource,           &collection_view_source_factory },
    { RuntimeClass_Windows_UI_Xaml_Data_PropertyChangedEventArgs,       &property_changed_event_args_factory },
    { RuntimeClass_Windows_UI_Xaml_Interop_NotifyCollectionChangedEventArgs, &notify_collection_changed_event_args_factory },

    /* Windows.UI.Xaml.Markup */
    { RuntimeClass_Windows_UI_Xaml_Markup_MarkupExtension,              &markup_extension_factory },
    { RuntimeClass_Windows_UI_Xaml_Markup_XamlBindingHelper,            &xaml_binding_helper_factory },
    { RuntimeClass_Windows_UI_Xaml_Markup_XamlMarkupHelper,             &xaml_markup_helper_factory },
    { RuntimeClass_Windows_UI_Xaml_Markup_XamlReader,                   &xaml_reader_factory },

    /* Windows.UI.Xaml.Hosting */
    { RuntimeClass_Windows_UI_Xaml_Hosting_ElementCompositionPreview,   &element_composition_preview_factory },
    { RuntimeClass_Windows_UI_Xaml_Hosting_DesktopWindowXamlSource,     &desktop_window_xaml_source_factory },
    { RuntimeClass_Windows_UI_Xaml_Hosting_WindowsXamlManager,          &windows_xaml_manager_factory },
    { RuntimeClass_Windows_UI_Xaml_Hosting_XamlSourceFocusNavigationRequest, &xaml_source_focus_nav_request_factory },
    { RuntimeClass_Windows_UI_Xaml_Hosting_XamlSourceFocusNavigationResult,  &xaml_source_focus_nav_result_factory },
};

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buffer = WindowsGetStringRawBuffer( classid, NULL );
    size_t i;

    TRACE( "class %s, factory %p.\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_POINTER;
    *factory = NULL;
    if (!buffer || !*buffer) return CLASS_E_CLASSNOTAVAILABLE;

    for (i = 0; i < ARRAY_SIZE( core_factories ); i++)
    {
        if (!wcscmp( buffer, core_factories[i].class_name ) && *core_factories[i].factory)
            return IActivationFactory_QueryInterface( *core_factories[i].factory, &IID_IActivationFactory, (void **)factory );
    }

    /* Check registered Wave 2B providers (controls, media, shapes, animation, input, documents, automation) */
    for (i = 0; i < g_factory_provider_count; i++)
    {
        if (SUCCEEDED(g_factory_providers[i]( buffer, &IID_IActivationFactory, (void **)factory )) && *factory)
            return S_OK;
    }

    FIXME( "Runtime class %s not implemented.\n", debugstr_w( buffer ) );
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllCanUnloadNow( void )
{
    return S_FALSE;
}

extern void xaml_controls_init( void );
extern void xaml_media_init( void );
extern void xaml_render_init( void );

BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, void *reserved )
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls( hinst );
        xaml_dp_registry_init();
        xaml_controls_init();
        xaml_media_init();
        xaml_render_init();
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved)
        {
            xaml_set_global_metadata_provider( NULL );
            xaml_dp_registry_shutdown();
        }
        break;
    }
    return TRUE;
}

/* ============================================================================
 * Native Exports (preserved from windows.ui.xaml.spec)
 * ============================================================================ */
HRESULT CDECL CreateString( LPCWSTR source, UINT32 length, HSTRING *string )
{
    TRACE( "(%s, %u, %p)\n", debugstr_wn( source, length ), length, string );
    if (!string) return E_INVALIDARG;
    if (!length)
    {
        *string = NULL;
        return S_OK;
    }
    return WindowsCreateString( source, length, string );
}

HRESULT CDECL DeleteString( HSTRING string )
{
    TRACE( "(%p)\n", string );
    WindowsDeleteString( string );
    return S_OK;
}

HRESULT CDECL GetStringLen( HSTRING string, UINT32 *length )
{
    TRACE( "(%p, %p)\n", string, length );
    if (!length) return E_INVALIDARG;
    *length = WindowsGetStringLen( string );
    return S_OK;
}

HRESULT CDECL GetStringRawBuffer( HSTRING string, const WCHAR **buffer, UINT32 *length )
{
    TRACE( "(%p, %p, %p)\n", string, buffer, length );
    if (!buffer) return E_INVALIDARG;
    *buffer = WindowsGetStringRawBuffer( string, length );
    return S_OK;
}

HRESULT WINAPI CalculateAvailableMonitorRect( void *a1, void *a2, void *a3, void *a4,
                                              DWORD a5, DWORD a6, RECT *out_rect )
{
    FIXME( "(%p, %p, %p, %p, %lu, %lu, %p): stub\n", a1, a2, a3, a4, a5, a6, out_rect );
    if (out_rect) memset( out_rect, 0, sizeof(*out_rect) );
    return E_NOTIMPL;
}

HRESULT WINAPI CreateXamlUIPresenter( void *host, void **presenter )
{
    FIXME( "(%p, %p): stub\n", host, presenter );
    if (presenter) *presenter = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DisableDeferredInvoke( void )
{
    TRACE( "()\n" );
    return S_OK;
}

void * WINAPI GetDependencyObjectAddress( void *obj )
{
    struct xaml_object *xo;
    TRACE( "(%p)\n", obj );
    if (!obj) return NULL;
    xo = xaml_object_from_inspectable( (IInspectable *)obj );
    return xo ? (void *)xo : obj;
}

DWORD WINAPI GetErrorContextIndex( void )
{
    TRACE( "()\n" );
    return TLS_OUT_OF_INDEXES;
}

HRESULT WINAPI GetGlobalModuleParams( void *a1, void *a2, void *a3 )
{
    FIXME( "(%p, %p, %p): stub\n", a1, a2, a3 );
    return E_NOTIMPL;
}

HRESULT WINAPI InitializeXamlDiagnosticsEx( LPCWSTR endpoint, DWORD pid, LPCWSTR wsz_dll,
                                            LPCWSTR wsz_dll_dir, void *clsid, LPCWSTR init_data,
                                            DWORD flags, DWORD reserved, void *out )
{
    FIXME( "(%s, %lu, %s, %s, %p, %s, %#lx, %#lx, %p): stub\n",
           debugstr_w( endpoint ), pid, debugstr_w( wsz_dll ), debugstr_w( wsz_dll_dir ),
           clsid, debugstr_w( init_data ), flags, reserved, out );
    return E_NOTIMPL;
}

HRESULT WINAPI OverrideXamlMetadataProvider( void *provider )
{
    IXamlMetadataProvider *mp = NULL;
    TRACE( "(%p)\n", provider );
    if (provider && SUCCEEDED(IUnknown_QueryInterface( (IUnknown *)provider, &IID_IXamlMetadataProvider, (void **)&mp )))
    {
        xaml_set_global_metadata_provider( mp );
        IXamlMetadataProvider_Release( mp );
    }
    else if (!provider)
    {
        xaml_set_global_metadata_provider( NULL );
    }
    return S_OK;
}

HRESULT WINAPI OverrideXamlResourcePropertyBag( void *bag )
{
    FIXME( "(%p): stub\n", bag );
    return S_OK;
}
