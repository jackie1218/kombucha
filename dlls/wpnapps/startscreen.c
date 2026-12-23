/*
 * WinRT Windows.UI.StartScreen.StartScreenManager & SecondaryTile Implementation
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

#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(wpnapps);

static LONG g_ss_next_token = 0;

static CRITICAL_SECTION g_startscreen_cs;
static CRITICAL_SECTION_DEBUG g_startscreen_cs_debug =
{
    0, 0, &g_startscreen_cs,
    { &g_startscreen_cs_debug.ProcessLocksList, &g_startscreen_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": g_startscreen_cs") }
};
static CRITICAL_SECTION g_startscreen_cs = { &g_startscreen_cs_debug, -1, 0, 0, 0, 0 };

/* Session-tracked pinned app list entries (by DisplayInfo/pointer) & pinned SecondaryTiles */
static IAppListEntry **g_pinned_entries = NULL;
static UINT32 g_pinned_entry_count = 0;

static ISecondaryTile **g_pinned_tiles = NULL;
static UINT32 g_pinned_tile_count = 0;

static BOOL ss_hstring_eq( HSTRING a, HSTRING b )
{
    INT32 cmp = 0;
    if (!a && !b) return TRUE;
    if (WindowsIsStringEmpty( a ) && WindowsIsStringEmpty( b )) return TRUE;
    return SUCCEEDED(WindowsCompareStringOrdinal( a, b, &cmp )) && cmp == 0;
}

static BOOL ss_find_pinned_tile_locked( HSTRING tile_id, UINT32 *out_idx )
{
    UINT32 i;
    for (i = 0; i < g_pinned_tile_count; i++)
    {
        HSTRING existing_id = NULL;
        if (SUCCEEDED(ISecondaryTile_get_TileId( g_pinned_tiles[i], &existing_id )))
        {
            BOOL eq = ss_hstring_eq( existing_id, tile_id );
            if (existing_id) WindowsDeleteString( existing_id );
            if (eq)
            {
                if (out_idx) *out_idx = i;
                return TRUE;
            }
        }
    }
    return FALSE;
}

static BOOL ss_remove_pinned_tile( HSTRING tile_id )
{
    UINT32 idx;
    BOOL removed = FALSE;

    EnterCriticalSection( &g_startscreen_cs );
    if (ss_find_pinned_tile_locked( tile_id, &idx ))
    {
        ISecondaryTile_Release( g_pinned_tiles[idx] );
        if (idx + 1 < g_pinned_tile_count)
            memmove( &g_pinned_tiles[idx], &g_pinned_tiles[idx + 1],
                     (g_pinned_tile_count - idx - 1) * sizeof(*g_pinned_tiles) );
        g_pinned_tile_count--;
        removed = TRUE;
    }
    LeaveCriticalSection( &g_startscreen_cs );
    return removed;
}

static BOOL ss_add_or_update_pinned_tile( ISecondaryTile *tile )
{
    HSTRING tile_id = NULL;
    UINT32 idx;

    if (!tile) return FALSE;
    ISecondaryTile_get_TileId( tile, &tile_id );

    EnterCriticalSection( &g_startscreen_cs );
    if (ss_find_pinned_tile_locked( tile_id, &idx ))
    {
        if (g_pinned_tiles[idx] != tile)
        {
            ISecondaryTile_Release( g_pinned_tiles[idx] );
            g_pinned_tiles[idx] = tile;
            ISecondaryTile_AddRef( tile );
        }
    }
    else
    {
        ISecondaryTile **ne = realloc( g_pinned_tiles, (g_pinned_tile_count + 1) * sizeof(*ne) );
        if (!ne)
        {
            LeaveCriticalSection( &g_startscreen_cs );
            if (tile_id) WindowsDeleteString( tile_id );
            return FALSE;
        }
        g_pinned_tiles = ne;
        g_pinned_tiles[g_pinned_tile_count++] = tile;
        ISecondaryTile_AddRef( tile );
    }
    LeaveCriticalSection( &g_startscreen_cs );
    if (tile_id) WindowsDeleteString( tile_id );
    return TRUE;
}

/*
 * StartScreenManager (IStartScreenManager, IStartScreenManager2, Statics)
 */
struct start_screen_manager
{
    IStartScreenManager IStartScreenManager_iface;
    IStartScreenManager2 IStartScreenManager2_iface;
    LONG ref;
    IUser *user;
};

static inline struct start_screen_manager *impl_from_IStartScreenManager( IStartScreenManager *iface )
{
    return CONTAINING_RECORD( iface, struct start_screen_manager, IStartScreenManager_iface );
}

static HRESULT WINAPI ssm_QueryInterface( IStartScreenManager *iface, REFIID iid, void **out )
{
    struct start_screen_manager *impl = impl_from_IStartScreenManager( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IStartScreenManager ))
    {
        *out = &impl->IStartScreenManager_iface;
        IStartScreenManager_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IStartScreenManager2 ))
    {
        *out = &impl->IStartScreenManager2_iface;
        IStartScreenManager2_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ssm_AddRef( IStartScreenManager *iface )
{
    return InterlockedIncrement( &impl_from_IStartScreenManager( iface )->ref );
}

static ULONG WINAPI ssm_Release( IStartScreenManager *iface )
{
    struct start_screen_manager *impl = impl_from_IStartScreenManager( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->user) IUser_Release( impl->user );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ssm_GetIids( IStartScreenManager *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IStartScreenManager, IID_IStartScreenManager2 };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), c, iids );
}

static HRESULT WINAPI ssm_GetRuntimeClassName( IStartScreenManager *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.StartScreen.StartScreenManager";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI ssm_GetTrustLevel( IStartScreenManager *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI ssm_get_User( IStartScreenManager *iface, IUser **value )
{
    struct start_screen_manager *impl = impl_from_IStartScreenManager( iface );
    if (!value) return E_POINTER;
    *value = impl->user;
    if (*value) IUser_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI ssm_SupportsAppListEntry( IStartScreenManager *iface, IAppListEntry *entry, boolean *result )
{
    if (!result) return E_POINTER;
    *result = TRUE;
    return S_OK;
}

static HRESULT WINAPI ssm_ContainsAppListEntryAsync( IStartScreenManager *iface, IAppListEntry *entry,
                                                     __FIAsyncOperation_1_boolean **operation )
{
    boolean found = FALSE;
    UINT32 i;

    if (!operation) return E_POINTER;
    EnterCriticalSection( &g_startscreen_cs );
    for (i = 0; i < g_pinned_entry_count; i++)
    {
        if (g_pinned_entries[i] == entry)
        {
            found = TRUE;
            break;
        }
    }
    LeaveCriticalSection( &g_startscreen_cs );
    return wpnapps_create_async_op_bool( found, S_OK, operation );
}

static HRESULT WINAPI ssm_RequestAddAppListEntryAsync( IStartScreenManager *iface, IAppListEntry *entry,
                                                       __FIAsyncOperation_1_boolean **operation )
{
    UINT32 i;
    BOOL present = FALSE;

    if (!operation) return E_POINTER;
    if (entry)
    {
        EnterCriticalSection( &g_startscreen_cs );
        for (i = 0; i < g_pinned_entry_count; i++)
        {
            if (g_pinned_entries[i] == entry) { present = TRUE; break; }
        }
        if (!present)
        {
            IAppListEntry **ne = realloc( g_pinned_entries, (g_pinned_entry_count + 1) * sizeof(*ne) );
            if (ne)
            {
                g_pinned_entries = ne;
                g_pinned_entries[g_pinned_entry_count++] = entry;
                IAppListEntry_AddRef( entry );
            }
        }
        LeaveCriticalSection( &g_startscreen_cs );
    }
    return wpnapps_create_async_op_bool( TRUE, S_OK, operation );
}

static const IStartScreenManagerVtbl ssm_vtbl =
{
    ssm_QueryInterface, ssm_AddRef, ssm_Release,
    ssm_GetIids, ssm_GetRuntimeClassName, ssm_GetTrustLevel,
    ssm_get_User, ssm_SupportsAppListEntry, ssm_ContainsAppListEntryAsync, ssm_RequestAddAppListEntryAsync,
};

DEFINE_IINSPECTABLE( ssm2, IStartScreenManager2, struct start_screen_manager, IStartScreenManager_iface );

static HRESULT WINAPI ssm2_ContainsSecondaryTileAsync( IStartScreenManager2 *iface, HSTRING tile_id,
                                                       __FIAsyncOperation_1_boolean **operation )
{
    boolean found;
    if (!operation) return E_POINTER;
    EnterCriticalSection( &g_startscreen_cs );
    found = ss_find_pinned_tile_locked( tile_id, NULL ) ? TRUE : FALSE;
    LeaveCriticalSection( &g_startscreen_cs );
    return wpnapps_create_async_op_bool( found, S_OK, operation );
}

static HRESULT WINAPI ssm2_TryRemoveSecondaryTileAsync( IStartScreenManager2 *iface, HSTRING tile_id,
                                                        __FIAsyncOperation_1_boolean **operation )
{
    boolean removed;
    if (!operation) return E_POINTER;
    removed = ss_remove_pinned_tile( tile_id ) ? TRUE : FALSE;
    return wpnapps_create_async_op_bool( removed, S_OK, operation );
}

static const IStartScreenManager2Vtbl ssm2_vtbl =
{
    ssm2_QueryInterface, ssm2_AddRef, ssm2_Release,
    ssm2_GetIids, ssm2_GetRuntimeClassName, ssm2_GetTrustLevel,
    ssm2_ContainsSecondaryTileAsync, ssm2_TryRemoveSecondaryTileAsync,
};

static HRESULT create_start_screen_manager( IUser *user, IStartScreenManager **out )
{
    struct start_screen_manager *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IStartScreenManager_iface.lpVtbl = &ssm_vtbl;
    impl->IStartScreenManager2_iface.lpVtbl = &ssm2_vtbl;
    impl->ref = 1;
    impl->user = user;
    if (user) IUser_AddRef( user );
    *out = &impl->IStartScreenManager_iface;
    return S_OK;
}

struct ssm_factory
{
    IActivationFactory IActivationFactory_iface;
    IStartScreenManagerStatics IStartScreenManagerStatics_iface;
    LONG ref;
};

static inline struct ssm_factory *ssmf_from_act( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct ssm_factory, IActivationFactory_iface );
}

static HRESULT WINAPI ssmf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct ssm_factory *impl = ssmf_from_act( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IStartScreenManagerStatics ))
    {
        *out = &impl->IStartScreenManagerStatics_iface;
        IStartScreenManagerStatics_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ssmf_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &ssmf_from_act( iface )->ref ); }
static ULONG WINAPI ssmf_Release( IActivationFactory *iface ) { return InterlockedDecrement( &ssmf_from_act( iface )->ref ); }
static HRESULT WINAPI ssmf_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IStartScreenManagerStatics };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI ssmf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.StartScreen.StartScreenManager";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}
static HRESULT WINAPI ssmf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}
static HRESULT WINAPI ssmf_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}
static const IActivationFactoryVtbl ssmf_act_vtbl =
{
    ssmf_QueryInterface, ssmf_AddRef, ssmf_Release,
    ssmf_GetIids, ssmf_GetRuntimeClassName, ssmf_GetTrustLevel,
    ssmf_ActivateInstance,
};

DEFINE_IINSPECTABLE( ssmf_statics, IStartScreenManagerStatics, struct ssm_factory, IActivationFactory_iface );

static HRESULT WINAPI ssmf_GetDefault( IStartScreenManagerStatics *iface, IStartScreenManager **out )
{
    TRACE( "(%p, %p)\n", iface, out );
    return create_start_screen_manager( NULL, out );
}

static HRESULT WINAPI ssmf_GetForUser( IStartScreenManagerStatics *iface, IUser *user, IStartScreenManager **out )
{
    return create_start_screen_manager( user, out );
}

static const IStartScreenManagerStaticsVtbl ssmf_statics_vtbl =
{
    ssmf_statics_QueryInterface, ssmf_statics_AddRef, ssmf_statics_Release,
    ssmf_statics_GetIids, ssmf_statics_GetRuntimeClassName, ssmf_statics_GetTrustLevel,
    ssmf_GetDefault, ssmf_GetForUser,
};

static struct ssm_factory ssm_factory_inst =
{
    { &ssmf_act_vtbl },
    { &ssmf_statics_vtbl },
    1
};

IActivationFactory *start_screen_manager_factory = &ssm_factory_inst.IActivationFactory_iface;

/*
 * SecondaryTileVisualElements
 */
struct secondary_tile_visuals
{
    ISecondaryTileVisualElements ISecondaryTileVisualElements_iface;
    LONG ref;
    IUriRuntimeClass *sq30;
    IUriRuntimeClass *sq70;
    IUriRuntimeClass *sq150;
    IUriRuntimeClass *wide310;
    IUriRuntimeClass *sq310;
    ForegroundText fg_text;
    Color bg_color;
    boolean show_150;
    boolean show_wide;
    boolean show_310;
};

static inline struct secondary_tile_visuals *stve_from_iface( ISecondaryTileVisualElements *iface )
{
    return CONTAINING_RECORD( iface, struct secondary_tile_visuals, ISecondaryTileVisualElements_iface );
}

static void replace_uri( IUriRuntimeClass **slot, IUriRuntimeClass *val )
{
    if (*slot) IUriRuntimeClass_Release( *slot );
    *slot = val;
    if (val) IUriRuntimeClass_AddRef( val );
}

static HRESULT get_uri( IUriRuntimeClass *val, IUriRuntimeClass **out )
{
    if (!out) return E_POINTER;
    *out = val;
    if (val) IUriRuntimeClass_AddRef( val );
    return S_OK;
}

static HRESULT WINAPI stve_QueryInterface( ISecondaryTileVisualElements *iface, REFIID iid, void **out )
{
    struct secondary_tile_visuals *impl = stve_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ISecondaryTileVisualElements ))
    {
        *out = &impl->ISecondaryTileVisualElements_iface;
        ISecondaryTileVisualElements_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI stve_AddRef( ISecondaryTileVisualElements *iface )
{
    return InterlockedIncrement( &stve_from_iface( iface )->ref );
}
static ULONG WINAPI stve_Release( ISecondaryTileVisualElements *iface )
{
    struct secondary_tile_visuals *impl = stve_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->sq30) IUriRuntimeClass_Release( impl->sq30 );
        if (impl->sq70) IUriRuntimeClass_Release( impl->sq70 );
        if (impl->sq150) IUriRuntimeClass_Release( impl->sq150 );
        if (impl->wide310) IUriRuntimeClass_Release( impl->wide310 );
        if (impl->sq310) IUriRuntimeClass_Release( impl->sq310 );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI stve_GetIids( ISecondaryTileVisualElements *iface, ULONG *c, IID **iids )
{
    return wpnapps_alloc_iids( &IID_ISecondaryTileVisualElements, 1, c, iids );
}
static HRESULT WINAPI stve_GetRuntimeClassName( ISecondaryTileVisualElements *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.StartScreen.SecondaryTileVisualElements";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}
static HRESULT WINAPI stve_GetTrustLevel( ISecondaryTileVisualElements *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}
static HRESULT WINAPI stve_put_Sq30( ISecondaryTileVisualElements *i, IUriRuntimeClass *v ) { replace_uri( &stve_from_iface(i)->sq30, v ); return S_OK; }
static HRESULT WINAPI stve_get_Sq30( ISecondaryTileVisualElements *i, IUriRuntimeClass **v ) { return get_uri( stve_from_iface(i)->sq30, v ); }
static HRESULT WINAPI stve_put_Sq70( ISecondaryTileVisualElements *i, IUriRuntimeClass *v ) { replace_uri( &stve_from_iface(i)->sq70, v ); return S_OK; }
static HRESULT WINAPI stve_get_Sq70( ISecondaryTileVisualElements *i, IUriRuntimeClass **v ) { return get_uri( stve_from_iface(i)->sq70, v ); }
static HRESULT WINAPI stve_put_Sq150( ISecondaryTileVisualElements *i, IUriRuntimeClass *v ) { replace_uri( &stve_from_iface(i)->sq150, v ); return S_OK; }
static HRESULT WINAPI stve_get_Sq150( ISecondaryTileVisualElements *i, IUriRuntimeClass **v ) { return get_uri( stve_from_iface(i)->sq150, v ); }
static HRESULT WINAPI stve_put_Wide310( ISecondaryTileVisualElements *i, IUriRuntimeClass *v ) { replace_uri( &stve_from_iface(i)->wide310, v ); return S_OK; }
static HRESULT WINAPI stve_get_Wide310( ISecondaryTileVisualElements *i, IUriRuntimeClass **v ) { return get_uri( stve_from_iface(i)->wide310, v ); }
static HRESULT WINAPI stve_put_Sq310( ISecondaryTileVisualElements *i, IUriRuntimeClass *v ) { replace_uri( &stve_from_iface(i)->sq310, v ); return S_OK; }
static HRESULT WINAPI stve_get_Sq310( ISecondaryTileVisualElements *i, IUriRuntimeClass **v ) { return get_uri( stve_from_iface(i)->sq310, v ); }
static HRESULT WINAPI stve_put_Fg( ISecondaryTileVisualElements *i, ForegroundText v ) { stve_from_iface(i)->fg_text = v; return S_OK; }
static HRESULT WINAPI stve_get_Fg( ISecondaryTileVisualElements *i, ForegroundText *v ) { if (!v) return E_POINTER; *v = stve_from_iface(i)->fg_text; return S_OK; }
static HRESULT WINAPI stve_put_Bg( ISecondaryTileVisualElements *i, Color v ) { stve_from_iface(i)->bg_color = v; return S_OK; }
static HRESULT WINAPI stve_get_Bg( ISecondaryTileVisualElements *i, Color *v ) { if (!v) return E_POINTER; *v = stve_from_iface(i)->bg_color; return S_OK; }
static HRESULT WINAPI stve_put_Show150( ISecondaryTileVisualElements *i, boolean v ) { stve_from_iface(i)->show_150 = v; return S_OK; }
static HRESULT WINAPI stve_get_Show150( ISecondaryTileVisualElements *i, boolean *v ) { if (!v) return E_POINTER; *v = stve_from_iface(i)->show_150; return S_OK; }
static HRESULT WINAPI stve_put_ShowWide( ISecondaryTileVisualElements *i, boolean v ) { stve_from_iface(i)->show_wide = v; return S_OK; }
static HRESULT WINAPI stve_get_ShowWide( ISecondaryTileVisualElements *i, boolean *v ) { if (!v) return E_POINTER; *v = stve_from_iface(i)->show_wide; return S_OK; }
static HRESULT WINAPI stve_put_Show310( ISecondaryTileVisualElements *i, boolean v ) { stve_from_iface(i)->show_310 = v; return S_OK; }
static HRESULT WINAPI stve_get_Show310( ISecondaryTileVisualElements *i, boolean *v ) { if (!v) return E_POINTER; *v = stve_from_iface(i)->show_310; return S_OK; }

static const ISecondaryTileVisualElementsVtbl stve_vtbl =
{
    stve_QueryInterface, stve_AddRef, stve_Release,
    stve_GetIids, stve_GetRuntimeClassName, stve_GetTrustLevel,
    stve_put_Sq30, stve_get_Sq30, stve_put_Sq70, stve_get_Sq70,
    stve_put_Sq150, stve_get_Sq150, stve_put_Wide310, stve_get_Wide310,
    stve_put_Sq310, stve_get_Sq310, stve_put_Fg, stve_get_Fg,
    stve_put_Bg, stve_get_Bg, stve_put_Show150, stve_get_Show150,
    stve_put_ShowWide, stve_get_ShowWide, stve_put_Show310, stve_get_Show310,
};

/*
 * SecondaryTile (ISecondaryTile, ISecondaryTile2)
 */
struct secondary_tile
{
    ISecondaryTile ISecondaryTile_iface;
    ISecondaryTile2 ISecondaryTile2_iface;
    LONG ref;
    CRITICAL_SECTION cs;

    HSTRING tile_id;
    HSTRING arguments;
    HSTRING short_name;
    HSTRING display_name;
    HSTRING phonetic_name;
    IUriRuntimeClass *logo;
    IUriRuntimeClass *small_logo;
    IUriRuntimeClass *wide_logo;
    IUriRuntimeClass *lock_logo;
    boolean lock_display;
    TileOptions options;
    ForegroundText fg_text;
    Color bg_color;
    boolean roaming_enabled;
    ISecondaryTileVisualElements *visuals;
};

static inline struct secondary_tile *impl_from_ISecondaryTile( ISecondaryTile *iface )
{
    return CONTAINING_RECORD( iface, struct secondary_tile, ISecondaryTile_iface );
}

static HRESULT WINAPI sec_tile_QueryInterface( ISecondaryTile *iface, REFIID iid, void **out )
{
    struct secondary_tile *impl = impl_from_ISecondaryTile( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ISecondaryTile ))
    {
        *out = &impl->ISecondaryTile_iface;
        ISecondaryTile_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ISecondaryTile2 ))
    {
        *out = &impl->ISecondaryTile2_iface;
        ISecondaryTile2_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sec_tile_AddRef( ISecondaryTile *iface )
{
    return InterlockedIncrement( &impl_from_ISecondaryTile( iface )->ref );
}

static ULONG WINAPI sec_tile_Release( ISecondaryTile *iface )
{
    struct secondary_tile *impl = impl_from_ISecondaryTile( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->tile_id) WindowsDeleteString( impl->tile_id );
        if (impl->arguments) WindowsDeleteString( impl->arguments );
        if (impl->short_name) WindowsDeleteString( impl->short_name );
        if (impl->display_name) WindowsDeleteString( impl->display_name );
        if (impl->phonetic_name) WindowsDeleteString( impl->phonetic_name );
        if (impl->logo) IUriRuntimeClass_Release( impl->logo );
        if (impl->small_logo) IUriRuntimeClass_Release( impl->small_logo );
        if (impl->wide_logo) IUriRuntimeClass_Release( impl->wide_logo );
        if (impl->lock_logo) IUriRuntimeClass_Release( impl->lock_logo );
        if (impl->visuals) ISecondaryTileVisualElements_Release( impl->visuals );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI sec_tile_GetIids( ISecondaryTile *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_ISecondaryTile, IID_ISecondaryTile2 };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), c, iids );
}

static HRESULT WINAPI sec_tile_GetRuntimeClassName( ISecondaryTile *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.StartScreen.SecondaryTile";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}

static HRESULT WINAPI sec_tile_GetTrustLevel( ISecondaryTile *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI sec_tile_put_TileId( ISecondaryTile *i, HSTRING v ) { return wpnapps_hstring_replace( &impl_from_ISecondaryTile(i)->tile_id, v ); }
static HRESULT WINAPI sec_tile_get_TileId( ISecondaryTile *i, HSTRING *v ) { return v ? WindowsDuplicateString( impl_from_ISecondaryTile(i)->tile_id, v ) : E_POINTER; }
static HRESULT WINAPI sec_tile_put_Arguments( ISecondaryTile *i, HSTRING v ) { return wpnapps_hstring_replace( &impl_from_ISecondaryTile(i)->arguments, v ); }
static HRESULT WINAPI sec_tile_get_Arguments( ISecondaryTile *i, HSTRING *v ) { return v ? WindowsDuplicateString( impl_from_ISecondaryTile(i)->arguments, v ) : E_POINTER; }
static HRESULT WINAPI sec_tile_put_ShortName( ISecondaryTile *i, HSTRING v ) { return wpnapps_hstring_replace( &impl_from_ISecondaryTile(i)->short_name, v ); }
static HRESULT WINAPI sec_tile_get_ShortName( ISecondaryTile *i, HSTRING *v ) { return v ? WindowsDuplicateString( impl_from_ISecondaryTile(i)->short_name, v ) : E_POINTER; }
static HRESULT WINAPI sec_tile_put_DisplayName( ISecondaryTile *i, HSTRING v ) { return wpnapps_hstring_replace( &impl_from_ISecondaryTile(i)->display_name, v ); }
static HRESULT WINAPI sec_tile_get_DisplayName( ISecondaryTile *i, HSTRING *v ) { return v ? WindowsDuplicateString( impl_from_ISecondaryTile(i)->display_name, v ) : E_POINTER; }
static HRESULT WINAPI sec_tile_put_Logo( ISecondaryTile *i, IUriRuntimeClass *v ) { replace_uri( &impl_from_ISecondaryTile(i)->logo, v ); return S_OK; }
static HRESULT WINAPI sec_tile_get_Logo( ISecondaryTile *i, IUriRuntimeClass **v ) { return get_uri( impl_from_ISecondaryTile(i)->logo, v ); }
static HRESULT WINAPI sec_tile_put_SmallLogo( ISecondaryTile *i, IUriRuntimeClass *v ) { replace_uri( &impl_from_ISecondaryTile(i)->small_logo, v ); return S_OK; }
static HRESULT WINAPI sec_tile_get_SmallLogo( ISecondaryTile *i, IUriRuntimeClass **v ) { return get_uri( impl_from_ISecondaryTile(i)->small_logo, v ); }
static HRESULT WINAPI sec_tile_put_WideLogo( ISecondaryTile *i, IUriRuntimeClass *v ) { replace_uri( &impl_from_ISecondaryTile(i)->wide_logo, v ); return S_OK; }
static HRESULT WINAPI sec_tile_get_WideLogo( ISecondaryTile *i, IUriRuntimeClass **v ) { return get_uri( impl_from_ISecondaryTile(i)->wide_logo, v ); }
static HRESULT WINAPI sec_tile_put_LockLogo( ISecondaryTile *i, IUriRuntimeClass *v ) { replace_uri( &impl_from_ISecondaryTile(i)->lock_logo, v ); return S_OK; }
static HRESULT WINAPI sec_tile_get_LockLogo( ISecondaryTile *i, IUriRuntimeClass **v ) { return get_uri( impl_from_ISecondaryTile(i)->lock_logo, v ); }
static HRESULT WINAPI sec_tile_put_LockDisplay( ISecondaryTile *i, boolean v ) { impl_from_ISecondaryTile(i)->lock_display = v; return S_OK; }
static HRESULT WINAPI sec_tile_get_LockDisplay( ISecondaryTile *i, boolean *v ) { if (!v) return E_POINTER; *v = impl_from_ISecondaryTile(i)->lock_display; return S_OK; }
static HRESULT WINAPI sec_tile_put_Options( ISecondaryTile *i, TileOptions v ) { impl_from_ISecondaryTile(i)->options = v; return S_OK; }
static HRESULT WINAPI sec_tile_get_Options( ISecondaryTile *i, TileOptions *v ) { if (!v) return E_POINTER; *v = impl_from_ISecondaryTile(i)->options; return S_OK; }
static HRESULT WINAPI sec_tile_put_Fg( ISecondaryTile *i, ForegroundText v ) { impl_from_ISecondaryTile(i)->fg_text = v; return S_OK; }
static HRESULT WINAPI sec_tile_get_Fg( ISecondaryTile *i, ForegroundText *v ) { if (!v) return E_POINTER; *v = impl_from_ISecondaryTile(i)->fg_text; return S_OK; }
static HRESULT WINAPI sec_tile_put_Bg( ISecondaryTile *i, Color v ) { impl_from_ISecondaryTile(i)->bg_color = v; return S_OK; }
static HRESULT WINAPI sec_tile_get_Bg( ISecondaryTile *i, Color *v ) { if (!v) return E_POINTER; *v = impl_from_ISecondaryTile(i)->bg_color; return S_OK; }

static HRESULT WINAPI sec_tile_RequestCreateAsync( ISecondaryTile *iface, __FIAsyncOperation_1_boolean **op )
{
    boolean ok = ss_add_or_update_pinned_tile( iface ) ? TRUE : FALSE;
    return wpnapps_create_async_op_bool( ok, S_OK, op );
}
static HRESULT WINAPI sec_tile_RequestCreateAsyncWithPoint( ISecondaryTile *iface, Point pt, __FIAsyncOperation_1_boolean **op )
{
    return sec_tile_RequestCreateAsync( iface, op );
}
static HRESULT WINAPI sec_tile_RequestCreateAsyncWithRect( ISecondaryTile *iface, Rect rect, __FIAsyncOperation_1_boolean **op )
{
    return sec_tile_RequestCreateAsync( iface, op );
}
static HRESULT WINAPI sec_tile_RequestCreateAsyncWithRectAndPlacement( ISecondaryTile *iface, Rect rect, Placement p, __FIAsyncOperation_1_boolean **op )
{
    return sec_tile_RequestCreateAsync( iface, op );
}
static HRESULT WINAPI sec_tile_RequestDeleteAsync( ISecondaryTile *iface, __FIAsyncOperation_1_boolean **op )
{
    struct secondary_tile *impl = impl_from_ISecondaryTile( iface );
    boolean removed = ss_remove_pinned_tile( impl->tile_id ) ? TRUE : FALSE;
    return wpnapps_create_async_op_bool( removed, S_OK, op );
}
static HRESULT WINAPI sec_tile_RequestDeleteAsyncWithPoint( ISecondaryTile *iface, Point pt, __FIAsyncOperation_1_boolean **op )
{
    return sec_tile_RequestDeleteAsync( iface, op );
}
static HRESULT WINAPI sec_tile_RequestDeleteAsyncWithRect( ISecondaryTile *iface, Rect rect, __FIAsyncOperation_1_boolean **op )
{
    return sec_tile_RequestDeleteAsync( iface, op );
}
static HRESULT WINAPI sec_tile_RequestDeleteAsyncWithRectAndPlacement( ISecondaryTile *iface, Rect rect, Placement p, __FIAsyncOperation_1_boolean **op )
{
    return sec_tile_RequestDeleteAsync( iface, op );
}
static HRESULT WINAPI sec_tile_UpdateAsync( ISecondaryTile *iface, __FIAsyncOperation_1_boolean **op )
{
    boolean ok = ss_add_or_update_pinned_tile( iface ) ? TRUE : FALSE;
    return wpnapps_create_async_op_bool( ok, S_OK, op );
}

static const ISecondaryTileVtbl sec_tile_vtbl =
{
    sec_tile_QueryInterface, sec_tile_AddRef, sec_tile_Release,
    sec_tile_GetIids, sec_tile_GetRuntimeClassName, sec_tile_GetTrustLevel,
    sec_tile_put_TileId, sec_tile_get_TileId,
    sec_tile_put_Arguments, sec_tile_get_Arguments,
    sec_tile_put_ShortName, sec_tile_get_ShortName,
    sec_tile_put_DisplayName, sec_tile_get_DisplayName,
    sec_tile_put_Logo, sec_tile_get_Logo,
    sec_tile_put_SmallLogo, sec_tile_get_SmallLogo,
    sec_tile_put_WideLogo, sec_tile_get_WideLogo,
    sec_tile_put_LockLogo, sec_tile_get_LockLogo,
    sec_tile_put_LockDisplay, sec_tile_get_LockDisplay,
    sec_tile_put_Options, sec_tile_get_Options,
    sec_tile_put_Fg, sec_tile_get_Fg,
    sec_tile_put_Bg, sec_tile_get_Bg,
    sec_tile_RequestCreateAsync, sec_tile_RequestCreateAsyncWithPoint,
    sec_tile_RequestCreateAsyncWithRect, sec_tile_RequestCreateAsyncWithRectAndPlacement,
    sec_tile_RequestDeleteAsync, sec_tile_RequestDeleteAsyncWithPoint,
    sec_tile_RequestDeleteAsyncWithRect, sec_tile_RequestDeleteAsyncWithRectAndPlacement,
    sec_tile_UpdateAsync,
};

DEFINE_IINSPECTABLE( sec_tile2, ISecondaryTile2, struct secondary_tile, ISecondaryTile_iface );

static HRESULT WINAPI sec_tile2_put_PhoneticName( ISecondaryTile2 *i, HSTRING v )
{
    return wpnapps_hstring_replace( &impl_from_ISecondaryTile2(i)->phonetic_name, v );
}
static HRESULT WINAPI sec_tile2_get_PhoneticName( ISecondaryTile2 *i, HSTRING *v )
{
    return v ? WindowsDuplicateString( impl_from_ISecondaryTile2(i)->phonetic_name, v ) : E_POINTER;
}
static HRESULT WINAPI sec_tile2_get_VisualElements( ISecondaryTile2 *i, ISecondaryTileVisualElements **v )
{
    struct secondary_tile *impl = impl_from_ISecondaryTile2( i );
    if (!v) return E_POINTER;
    *v = impl->visuals;
    if (*v) ISecondaryTileVisualElements_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI sec_tile2_put_RoamingEnabled( ISecondaryTile2 *i, boolean v )
{
    impl_from_ISecondaryTile2(i)->roaming_enabled = v;
    return S_OK;
}
static HRESULT WINAPI sec_tile2_get_RoamingEnabled( ISecondaryTile2 *i, boolean *v )
{
    if (!v) return E_POINTER;
    *v = impl_from_ISecondaryTile2(i)->roaming_enabled;
    return S_OK;
}
static HRESULT WINAPI sec_tile2_add_VisualElementsRequested( ISecondaryTile2 *i,
                                                             __FITypedEventHandler_2_Windows__CUI__CStartScreen__CSecondaryTile_Windows__CUI__CStartScreen__CVisualElementsRequestedEventArgs *h,
                                                             EventRegistrationToken *token )
{
    if (!h || !token) return E_INVALIDARG;
    token->value = InterlockedIncrement( &g_ss_next_token );
    return S_OK;
}
static HRESULT WINAPI sec_tile2_remove_VisualElementsRequested( ISecondaryTile2 *i, EventRegistrationToken token )
{
    return S_OK;
}

static const ISecondaryTile2Vtbl sec_tile2_vtbl =
{
    sec_tile2_QueryInterface, sec_tile2_AddRef, sec_tile2_Release,
    sec_tile2_GetIids, sec_tile2_GetRuntimeClassName, sec_tile2_GetTrustLevel,
    sec_tile2_put_PhoneticName, sec_tile2_get_PhoneticName,
    sec_tile2_get_VisualElements,
    sec_tile2_put_RoamingEnabled, sec_tile2_get_RoamingEnabled,
    sec_tile2_add_VisualElementsRequested, sec_tile2_remove_VisualElementsRequested,
};

static HRESULT create_secondary_tile( HSTRING tile_id, HSTRING short_name, HSTRING display_name,
                                      HSTRING args, TileOptions opts, IUriRuntimeClass *logo,
                                      IUriRuntimeClass *wide_logo, ISecondaryTile **out )
{
    struct secondary_tile *impl;
    struct secondary_tile_visuals *vis;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    if (!(vis = calloc( 1, sizeof(*vis) )))
    {
        free( impl );
        return E_OUTOFMEMORY;
    }

    vis->ISecondaryTileVisualElements_iface.lpVtbl = &stve_vtbl;
    vis->ref = 1;
    replace_uri( &vis->sq150, logo );
    replace_uri( &vis->wide310, wide_logo );

    impl->ISecondaryTile_iface.lpVtbl = &sec_tile_vtbl;
    impl->ISecondaryTile2_iface.lpVtbl = &sec_tile2_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    wpnapps_hstring_replace( &impl->tile_id, tile_id );
    wpnapps_hstring_replace( &impl->short_name, short_name );
    wpnapps_hstring_replace( &impl->display_name, display_name );
    wpnapps_hstring_replace( &impl->arguments, args );
    impl->options = opts;
    replace_uri( &impl->logo, logo );
    replace_uri( &impl->wide_logo, wide_logo );
    impl->roaming_enabled = TRUE;
    impl->visuals = &vis->ISecondaryTileVisualElements_iface;

    *out = &impl->ISecondaryTile_iface;
    return S_OK;
}

/*
 * SecondaryTile Factory / Statics
 */
struct sec_tile_factory
{
    IActivationFactory IActivationFactory_iface;
    ISecondaryTileFactory ISecondaryTileFactory_iface;
    ISecondaryTileFactory2 ISecondaryTileFactory2_iface;
    ISecondaryTileStatics ISecondaryTileStatics_iface;
    LONG ref;
};

static inline struct sec_tile_factory *stf_from_act( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct sec_tile_factory, IActivationFactory_iface );
}

static HRESULT WINAPI sec_tf_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct sec_tile_factory *impl = stf_from_act( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &wpnapps_iid_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ISecondaryTileFactory ))
    {
        *out = &impl->ISecondaryTileFactory_iface;
        ISecondaryTileFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ISecondaryTileFactory2 ))
    {
        *out = &impl->ISecondaryTileFactory2_iface;
        ISecondaryTileFactory2_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ISecondaryTileStatics ))
    {
        *out = &impl->ISecondaryTileStatics_iface;
        ISecondaryTileStatics_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sec_tf_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &stf_from_act( iface )->ref ); }
static ULONG WINAPI sec_tf_Release( IActivationFactory *iface ) { return InterlockedDecrement( &stf_from_act( iface )->ref ); }
static HRESULT WINAPI sec_tf_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] =
    {
        IID_IActivationFactory, IID_ISecondaryTileFactory,
        IID_ISecondaryTileFactory2, IID_ISecondaryTileStatics,
    };
    return wpnapps_alloc_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI sec_tf_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    static const WCHAR s[] = L"Windows.UI.StartScreen.SecondaryTile";
    if (!name) return E_POINTER;
    return WindowsCreateString( s, ARRAY_SIZE(s) - 1, name );
}
static HRESULT WINAPI sec_tf_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = PartialTrust;
    return S_OK;
}
static HRESULT WINAPI sec_tf_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    ISecondaryTile *tile = NULL;
    HRESULT hr = create_secondary_tile( NULL, NULL, NULL, NULL, TileOptions_None, NULL, NULL, &tile );
    if (FAILED(hr)) return hr;
    *out = (IInspectable *)tile;
    return S_OK;
}

static const IActivationFactoryVtbl sec_tf_act_vtbl =
{
    sec_tf_QueryInterface, sec_tf_AddRef, sec_tf_Release,
    sec_tf_GetIids, sec_tf_GetRuntimeClassName, sec_tf_GetTrustLevel,
    sec_tf_ActivateInstance,
};

DEFINE_IINSPECTABLE( sec_tf_factory, ISecondaryTileFactory, struct sec_tile_factory, IActivationFactory_iface );

static HRESULT WINAPI sec_tf_CreateTile( ISecondaryTileFactory *iface, HSTRING id, HSTRING short_name,
                                         HSTRING display_name, HSTRING args, TileOptions opts,
                                         IUriRuntimeClass *logo, ISecondaryTile **out )
{
    return create_secondary_tile( id, short_name, display_name, args, opts, logo, NULL, out );
}
static HRESULT WINAPI sec_tf_CreateWideTile( ISecondaryTileFactory *iface, HSTRING id, HSTRING short_name,
                                             HSTRING display_name, HSTRING args, TileOptions opts,
                                             IUriRuntimeClass *logo, IUriRuntimeClass *wide_logo,
                                             ISecondaryTile **out )
{
    return create_secondary_tile( id, short_name, display_name, args, opts, logo, wide_logo, out );
}
static HRESULT WINAPI sec_tf_CreateWithId( ISecondaryTileFactory *iface, HSTRING id, ISecondaryTile **out )
{
    return create_secondary_tile( id, NULL, NULL, NULL, TileOptions_None, NULL, NULL, out );
}

static const ISecondaryTileFactoryVtbl sec_tf_factory_vtbl =
{
    sec_tf_factory_QueryInterface, sec_tf_factory_AddRef, sec_tf_factory_Release,
    sec_tf_factory_GetIids, sec_tf_factory_GetRuntimeClassName, sec_tf_factory_GetTrustLevel,
    sec_tf_CreateTile, sec_tf_CreateWideTile, sec_tf_CreateWithId,
};

DEFINE_IINSPECTABLE( sec_tf_factory2, ISecondaryTileFactory2, struct sec_tile_factory, IActivationFactory_iface );

static HRESULT WINAPI sec_tf_CreateMinimalTile( ISecondaryTileFactory2 *iface, HSTRING id, HSTRING display_name,
                                                HSTRING args, IUriRuntimeClass *logo, TileSize size,
                                                ISecondaryTile **out )
{
    return create_secondary_tile( id, display_name, display_name, args, TileOptions_None, logo, NULL, out );
}

static const ISecondaryTileFactory2Vtbl sec_tf_factory2_vtbl =
{
    sec_tf_factory2_QueryInterface, sec_tf_factory2_AddRef, sec_tf_factory2_Release,
    sec_tf_factory2_GetIids, sec_tf_factory2_GetRuntimeClassName, sec_tf_factory2_GetTrustLevel,
    sec_tf_CreateMinimalTile,
};

DEFINE_IINSPECTABLE( sec_tf_statics, ISecondaryTileStatics, struct sec_tile_factory, IActivationFactory_iface );

static HRESULT WINAPI sec_tf_Exists( ISecondaryTileStatics *iface, HSTRING tile_id, boolean *exists )
{
    if (!exists) return E_POINTER;
    EnterCriticalSection( &g_startscreen_cs );
    *exists = ss_find_pinned_tile_locked( tile_id, NULL ) ? TRUE : FALSE;
    LeaveCriticalSection( &g_startscreen_cs );
    return S_OK;
}

static HRESULT sec_tf_find_all_common( __FIAsyncOperation_1___FIVectorView_1_Windows__CUI__CStartScreen__CSecondaryTile **op )
{
    void *view = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    EnterCriticalSection( &g_startscreen_cs );
    hr = wpnapps_create_vector_view_iface(
        &IID___FIVectorView_1_Windows__CUI__CStartScreen__CSecondaryTile,
        &IID___FIIterable_1_Windows__CUI__CStartScreen__CSecondaryTile,
        &IID___FIIterator_1_Windows__CUI__CStartScreen__CSecondaryTile,
        L"Windows.Foundation.Collections.IVectorView`1<Windows.UI.StartScreen.SecondaryTile>",
        (IUnknown *const *)g_pinned_tiles, g_pinned_tile_count, &view );
    LeaveCriticalSection( &g_startscreen_cs );
    if (FAILED(hr)) return hr;

    hr = wpnapps_create_async_op_iface(
        &IID___FIAsyncOperation_1___FIVectorView_1_Windows__CUI__CStartScreen__CSecondaryTile,
        L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.UI.StartScreen.SecondaryTile>>",
        (IUnknown *)view, S_OK, (void **)op );
    IUnknown_Release( (IUnknown *)view );
    return hr;
}

static HRESULT WINAPI sec_tf_FindAllAsync( ISecondaryTileStatics *iface,
                                           __FIAsyncOperation_1___FIVectorView_1_Windows__CUI__CStartScreen__CSecondaryTile **op )
{
    return sec_tf_find_all_common( op );
}

static HRESULT WINAPI sec_tf_FindAllForApplicationAsync( ISecondaryTileStatics *iface, HSTRING app_id,
                                                         __FIAsyncOperation_1___FIVectorView_1_Windows__CUI__CStartScreen__CSecondaryTile **op )
{
    return sec_tf_find_all_common( op );
}

static HRESULT WINAPI sec_tf_FindAllForPackageAsync( ISecondaryTileStatics *iface,
                                                     __FIAsyncOperation_1___FIVectorView_1_Windows__CUI__CStartScreen__CSecondaryTile **op )
{
    return sec_tf_find_all_common( op );
}

static const ISecondaryTileStaticsVtbl sec_tf_statics_vtbl =
{
    sec_tf_statics_QueryInterface, sec_tf_statics_AddRef, sec_tf_statics_Release,
    sec_tf_statics_GetIids, sec_tf_statics_GetRuntimeClassName, sec_tf_statics_GetTrustLevel,
    sec_tf_Exists, sec_tf_FindAllAsync, sec_tf_FindAllForApplicationAsync, sec_tf_FindAllForPackageAsync,
};

static struct sec_tile_factory sec_tile_factory_inst =
{
    { &sec_tf_act_vtbl },
    { &sec_tf_factory_vtbl },
    { &sec_tf_factory2_vtbl },
    { &sec_tf_statics_vtbl },
    1
};

IActivationFactory *secondary_tile_factory = &sec_tile_factory_inst.IActivationFactory_iface;
