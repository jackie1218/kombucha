/* WinRT Windows.UI.Xaml D2D1 / DirectWrite / WIC Rendering Engine
 *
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

#include <stdarg.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "objbase.h"
#include "d2d1.h"
#include "d3d11.h"
#include "dxgi.h"
#include "dwrite.h"
#include "wincodec.h"
#include "winhttp.h"

#define WIDL_using_Windows_UI_Composition
#define WIDL_using_Windows_Foundation_Numerics
#include "controls_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

#ifndef D2DERR_RECREATE_TARGET
#define D2DERR_RECREATE_TARGET ((HRESULT)0x8899000C)
#endif

#define XAML_MAX_RENDER_DEPTH 64
#define XAML_RENDER_PROP L"KombuchaXamlRenderState"
#define WM_XAML_IMAGE_READY (WM_APP + 0x10)
#define XAML_RENDER_TIMER_ID 0x5841

/* Cross-file declarations implemented in layout_input.c / brushes.c */
extern UINT32 xaml_visual_collect_children( struct xaml_uielement *elem, struct xaml_uielement **stack_buf,
                                            UINT32 stack_cap, struct xaml_uielement ***out_children );
extern void xaml_transform_compute_matrix( struct xaml_uielement *elem, FLOAT m[6] );
extern BOOL xaml_input_handle_window_message( struct xaml_window *win, HWND hwnd, UINT msg,
                                              WPARAM wparam, LPARAM lparam, LRESULT *result );
extern void xaml_input_on_window_destroyed( struct xaml_window *win );
extern struct xaml_uielement *xaml_input_get_hovered_element( struct xaml_window *win );
extern struct xaml_uielement *xaml_input_get_pressed_element( struct xaml_window *win );
extern struct xaml_uielement *xaml_input_get_focused_element( struct xaml_window *win );

extern void xaml_composition_target_fire_rendering( void );
extern void xaml_composition_target_fire_rendered( INT64 duration_ticks );
extern BOOL xaml_composition_target_has_rendering_handlers( void );
extern BOOL xaml_image_source_get_pixels( IImageSource *src, const BYTE **out_pixels, UINT32 *out_w, UINT32 *out_h, UINT32 *out_gen );
extern BOOL xaml_image_source_get_dimensions( IImageSource *src, UINT32 *out_w, UINT32 *out_h );
extern void xaml_image_source_ensure_loaded( IImageSource *src );
extern BOOL xaml_loaded_surface_get_pixels( ILoadedImageSurface *surf, const BYTE **out_pixels, UINT32 *out_w, UINT32 *out_h );
extern void xaml_image_source_pump_completions( void );
extern BOOL xaml_loaded_surface_get_pixels( ILoadedImageSurface *surf, const BYTE **out_pixels, UINT32 *out_w, UINT32 *out_h );

/* Exported helpers implemented in this file */
void xaml_render_init( void );
void xaml_render_update_frame_timer( void );
void xaml_render_post_image_ready( void );
BOOL xaml_render_resolve_uri_to_path( const WCHAR *uri, WCHAR *out_path, DWORD out_cch );
BOOL xaml_render_decode_wic_bytes( const BYTE *data, UINT32 len, UINT32 decode_w, UINT32 decode_h,
                                   BYTE **out_pixels, UINT32 *out_w, UINT32 *out_h );
BOOL xaml_render_decode_wic_file( const WCHAR *path, UINT32 decode_w, UINT32 decode_h,
                                  BYTE **out_pixels, UINT32 *out_w, UINT32 *out_h );
BOOL xaml_render_download_http_bytes( const WCHAR *uri, BYTE **out_data, UINT32 *out_len );

/* ============================================================================
 * Local Standard Public GUIDs (avoids initguid.h symbol duplication)
 * ============================================================================ */
static const GUID local_IID_ID2D1Factory =
    { 0x06152247, 0x6f50, 0x465a, { 0x92, 0x45, 0x11, 0x8b, 0xfd, 0x3b, 0x60, 0x07 } };
static const GUID local_IID_IDWriteFactory =
    { 0xb859ee5a, 0xd838, 0x4b5b, { 0xa2, 0xe8, 0x1a, 0xdc, 0x7d, 0x93, 0xdb, 0x48 } };
static const GUID local_IID_IDWriteFontFileEnumerator =
    { 0x72755049, 0x5ff7, 0x435d, { 0x83, 0x48, 0x4b, 0xe9, 0x7c, 0xfa, 0x6c, 0x7c } };
static const GUID local_IID_IDWriteFontCollectionLoader =
    { 0xcca920e4, 0x52f0, 0x492b, { 0xbf, 0xa8, 0x29, 0xc7, 0x2e, 0xe0, 0xa4, 0x68 } };
static const GUID local_CLSID_WICImagingFactory =
    { 0xcacaf262, 0x9370, 0x4615, { 0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a } };
static const GUID local_IID_IWICImagingFactory =
    { 0xec5ec8a9, 0xc395, 0x4314, { 0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70 } };
static const GUID local_GUID_WICPixelFormat32bppPBGRA =
    { 0x6fddc324, 0x4e03, 0x4bfe, { 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x10 } };
static const GUID local_IID_IDXGISwapChain =
    { 0x310d36a0, 0xd2e7, 0x4c0a, { 0xaa, 0x04, 0x6a, 0x9d, 0x23, 0xb8, 0x88, 0x6a } };
static const GUID local_IID_ID3D11Texture2D =
    { 0x6f15aaf2, 0xd208, 0x4e89, { 0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c } };
static const GUID local_IID_ID3D10Multithread =
    { 0x9b7e4e00, 0x342c, 0x4106, { 0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0 } };
static const GUID local_IID_IDXGIVkPresentedFrame =
    { 0xc8b2f419, 0x7d3a, 0x4e8b, { 0x9c, 0x61, 0x5f, 0x4a, 0x2e, 0x10, 0x8d, 0x37 } };

typedef struct IDXGIVkPresentedFrameLocal IDXGIVkPresentedFrameLocal;
typedef struct IDXGIVkPresentedFrameLocalVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IDXGIVkPresentedFrameLocal *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( IDXGIVkPresentedFrameLocal * );
    ULONG (STDMETHODCALLTYPE *Release)( IDXGIVkPresentedFrameLocal * );
    void (STDMETHODCALLTYPE *EnablePresentedFrameCapture)( IDXGIVkPresentedFrameLocal * );
    HRESULT (STDMETHODCALLTYPE *AcquirePresentedFrame)( IDXGIVkPresentedFrameLocal *, UINT *, UINT *,
                                                        DXGI_FORMAT *, UINT *, const void **, UINT64 * );
    void (STDMETHODCALLTYPE *ReleasePresentedFrame)( IDXGIVkPresentedFrameLocal * );
} IDXGIVkPresentedFrameLocalVtbl;
struct IDXGIVkPresentedFrameLocal { const IDXGIVkPresentedFrameLocalVtbl *lpVtbl; };

typedef struct ID3D10MultithreadLocal ID3D10MultithreadLocal;
typedef struct ID3D10MultithreadLocalVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ID3D10MultithreadLocal *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( ID3D10MultithreadLocal * );
    ULONG (STDMETHODCALLTYPE *Release)( ID3D10MultithreadLocal * );
    void (STDMETHODCALLTYPE *Enter)( ID3D10MultithreadLocal * );
    void (STDMETHODCALLTYPE *Leave)( ID3D10MultithreadLocal * );
    BOOL (STDMETHODCALLTYPE *SetMultithreadProtected)( ID3D10MultithreadLocal *, BOOL );
    BOOL (STDMETHODCALLTYPE *GetMultithreadProtected)( ID3D10MultithreadLocal * );
} ID3D10MultithreadLocalVtbl;
struct ID3D10MultithreadLocal { const ID3D10MultithreadLocalVtbl *lpVtbl; };

/* ============================================================================
 * Lazy-Loaded D2D1, DirectWrite, and WIC Factories
 * ============================================================================ */
typedef HRESULT (WINAPI *pfn_D2D1CreateFactory)( D2D1_FACTORY_TYPE, REFIID, const D2D1_FACTORY_OPTIONS *, void ** );
typedef HRESULT (WINAPI *pfn_DWriteCreateFactory)( DWRITE_FACTORY_TYPE, REFIID, IUnknown ** );

static INIT_ONCE g_render_cs_once = INIT_ONCE_STATIC_INIT;
static CRITICAL_SECTION g_render_cs;

static ID2D1Factory *g_d2d_factory = NULL;
static BOOL g_d2d_init_attempted = FALSE;

static IDWriteFactory *g_dwrite_factory = NULL;
static BOOL g_dwrite_init_attempted = FALSE;

static IWICImagingFactory *g_wic_factory = NULL;
static BOOL g_wic_init_attempted = FALSE;

static BOOL CALLBACK init_render_cs_cb( INIT_ONCE *once, void *param, void **ctx )
{
    InitializeCriticalSection( &g_render_cs );
    return TRUE;
}

static void lock_render( void )
{
    InitOnceExecuteOnce( &g_render_cs_once, init_render_cs_cb, NULL, NULL );
    EnterCriticalSection( &g_render_cs );
}

static void unlock_render( void )
{
    LeaveCriticalSection( &g_render_cs );
}

static ID2D1Factory *ensure_d2d_factory( void )
{
    ID2D1Factory *factory;

    lock_render();
    if (!g_d2d_factory && !g_d2d_init_attempted)
    {
        HMODULE mod;
        g_d2d_init_attempted = TRUE;
        mod = LoadLibraryW( L"d2d1.dll" );
        if (mod)
        {
            pfn_D2D1CreateFactory fn = (pfn_D2D1CreateFactory)GetProcAddress( mod, "D2D1CreateFactory" );
            if (fn)
            {
                D2D1_FACTORY_OPTIONS opts;
                HRESULT hr;
                opts.debugLevel = D2D1_DEBUG_LEVEL_NONE;
                hr = fn( D2D1_FACTORY_TYPE_SINGLE_THREADED, &local_IID_ID2D1Factory, &opts, (void **)&g_d2d_factory );
                if (FAILED(hr))
                {
                    WARN( "D2D1CreateFactory failed: %#lx (falling back gracefully)\n", hr );
                    g_d2d_factory = NULL;
                }
            }
        }
        else
        {
            WARN( "d2d1.dll unavailable; software/headless fallback active\n" );
        }
    }
    factory = g_d2d_factory;
    unlock_render();
    return factory;
}

static IDWriteFactory *ensure_dwrite_factory( void )
{
    IDWriteFactory *factory;

    lock_render();
    if (!g_dwrite_factory && !g_dwrite_init_attempted)
    {
        HMODULE mod;
        g_dwrite_init_attempted = TRUE;
        mod = LoadLibraryW( L"dwrite.dll" );
        if (mod)
        {
            pfn_DWriteCreateFactory fn = (pfn_DWriteCreateFactory)GetProcAddress( mod, "DWriteCreateFactory" );
            if (fn)
            {
                HRESULT hr = fn( DWRITE_FACTORY_TYPE_SHARED, &local_IID_IDWriteFactory, (IUnknown **)&g_dwrite_factory );
                if (FAILED(hr))
                {
                    WARN( "DWriteCreateFactory failed: %#lx (GDI metric fallback active)\n", hr );
                    g_dwrite_factory = NULL;
                }
            }
        }
        else
        {
            WARN( "dwrite.dll unavailable; GDI metric fallback active\n" );
        }
    }
    factory = g_dwrite_factory;
    unlock_render();
    return factory;
}

static IWICImagingFactory *ensure_wic_factory( void )
{
    IWICImagingFactory *factory;

    lock_render();
    if (!g_wic_factory && !g_wic_init_attempted)
    {
        HRESULT hr;
        g_wic_init_attempted = TRUE;
        hr = CoCreateInstance( &local_CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                               &local_IID_IWICImagingFactory, (void **)&g_wic_factory );
        if (FAILED(hr))
        {
            WARN( "CoCreateInstance(WICImagingFactory) failed: %#lx\n", hr );
            g_wic_factory = NULL;
        }
    }
    factory = g_wic_factory;
    unlock_render();
    return factory;
}

/* ============================================================================
 * Per-Window Render State & Bitmap Cache
 * ============================================================================ */
struct xaml_bitmap_cache_entry
{
    struct list entry;
    WCHAR *uri;
    ID2D1Bitmap *bitmap;
    UINT32 pixel_width;
    UINT32 pixel_height;
    BOOL load_failed;
};

struct xaml_mem_bitmap_entry
{
    struct list entry;
    void *source_key;
    UINT32 generation;
    ID2D1Bitmap *bitmap;
    UINT32 pixel_width;
    UINT32 pixel_height;
};

struct xaml_window_render_state
{
    struct list entry;
    struct xaml_window *win;
    HWND hwnd;
    WNDPROC orig_wndproc;
    ID2D1HwndRenderTarget *rt;
    UINT32 rt_width;
    UINT32 rt_height;
    BOOL rt_failed;
    BOOL in_paint;
    BOOL in_rendering_cb;
    BOOL rendering_cb_fired;
    BOOL timer_active;
    ID2D1SolidColorBrush *solid_brushes[4];
    UINT32 solid_brush_next;
    struct list bitmap_cache;
    struct list mem_bitmap_cache;
    /* Cached D3D11 staging readback & D2D1 bitmap for SwapChainBackgroundPanel */
    ID3D11Texture2D *sc_staging;
    ID3D11Device *sc_staging_dev;
    UINT32 sc_staging_w;
    UINT32 sc_staging_h;
    DXGI_FORMAT sc_staging_fmt;
    ID2D1Bitmap *sc_bitmap;
    UINT32 sc_bitmap_w;
    UINT32 sc_bitmap_h;
    UINT64 sc_last_frame_id;
    IUnknown *sc_last_swapchain;
    BYTE *sc_swizzle_buf;
    UINT32 sc_swizzle_cap;
};

/* Context passed to custom hooks->render(elem, render_ctx) */
struct xaml_render_context
{
    struct xaml_window *win;
    struct xaml_window_render_state *state;
    ID2D1HwndRenderTarget *rt;
    IDWriteFactory *dwrite;
    BOOL is_dark_theme;
    FLOAT effective_opacity;
    struct xaml_uielement *hovered;
    struct xaml_uielement *pressed;
    struct xaml_uielement *focused;
    D2D1_RECT_F world_clip;
    /* Optional XAML_PERF=1 per-frame profiling accumulators */
    BOOL perf;
    UINT32 perf_nodes_visited;
    UINT32 perf_nodes_visible;
    UINT32 perf_text_calls;
    UINT32 perf_brush_calls;
    UINT32 perf_image_calls;
    UINT32 perf_shape_calls;
    UINT32 perf_layer_calls;
    INT64 perf_text_layout_us;
    INT64 perf_text_draw_us;
    INT64 perf_brush_us;
    INT64 perf_image_us;
    INT64 perf_collect_us;
};

static BOOL xaml_perf_enabled( void )
{
    static int cached = -1;
    if (cached < 0)
    {
        char buf[16];
        DWORD n = GetEnvironmentVariableA( "XAML_PERF", buf, sizeof(buf) );
        cached = (n > 0 && buf[0] != '0') ? 1 : 0;
    }
    return cached != 0;
}

static INT64 xaml_perf_now_us( void )
{
    static LARGE_INTEGER freq;
    LARGE_INTEGER now;
    if (!freq.QuadPart) QueryPerformanceFrequency( &freq );
    QueryPerformanceCounter( &now );
    return freq.QuadPart ? (now.QuadPart * 1000000LL) / freq.QuadPart : 0;
}

static struct list g_render_windows = LIST_INIT( g_render_windows );

/* Global decoded-pixel cache for async HTTP/HTTPS images (protected by g_render_cs) */
struct xaml_http_image_entry
{
    struct list entry;
    WCHAR *uri;
    BYTE *pixels;       /* 32bpp PBGRA */
    UINT32 width;
    UINT32 height;
    BOOL done;
    BOOL failed;
};
static struct list g_http_images = LIST_INIT( g_http_images );

typedef HINTERNET (WINAPI *pfn_WinHttpOpen)( LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD );
typedef BOOL (WINAPI *pfn_WinHttpCrackUrl)( LPCWSTR, DWORD, DWORD, LPURL_COMPONENTSW );
typedef HINTERNET (WINAPI *pfn_WinHttpConnect)( HINTERNET, LPCWSTR, INTERNET_PORT, DWORD );
typedef HINTERNET (WINAPI *pfn_WinHttpOpenRequest)( HINTERNET, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR *, DWORD );
typedef BOOL (WINAPI *pfn_WinHttpAddRequestHeaders)( HINTERNET, LPCWSTR, DWORD, DWORD );
typedef BOOL (WINAPI *pfn_WinHttpSendRequest)( HINTERNET, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR );
typedef BOOL (WINAPI *pfn_WinHttpReceiveResponse)( HINTERNET, LPVOID );
typedef BOOL (WINAPI *pfn_WinHttpQueryHeaders)( HINTERNET, DWORD, LPCWSTR, LPVOID, LPDWORD, LPDWORD );
typedef BOOL (WINAPI *pfn_WinHttpReadData)( HINTERNET, LPVOID, DWORD, LPDWORD );
typedef BOOL (WINAPI *pfn_WinHttpCloseHandle)( HINTERNET );

static LONG g_image_ready_pending = 0;

void xaml_render_post_image_ready( void )
{
    struct xaml_window_render_state *st;
    HWND hwnds[16];
    UINT32 n = 0, i;

    if (InterlockedExchange( &g_image_ready_pending, 1 )) return;

    lock_render();
    LIST_FOR_EACH_ENTRY( st, &g_render_windows, struct xaml_window_render_state, entry )
    {
        if (st->hwnd && IsWindow( st->hwnd ) && n < ARRAY_SIZE( hwnds ))
            hwnds[n++] = st->hwnd;
    }
    unlock_render();

    if (n == 0)
    {
        /* Keep pending flag = 1 so attach_hwnd_subclass picks it up */
        return;
    }
    for (i = 0; i < n; i++)
        PostMessageW( hwnds[i], WM_XAML_IMAGE_READY, 0, 0 );
}

void xaml_render_update_frame_timer( void )
{
    BOOL want = xaml_composition_target_has_rendering_handlers() || xaml_swapchain_bg_panel_has_active();
    struct xaml_window_render_state *st;
    HWND hwnds[16];
    BOOL states[16];
    UINT32 n = 0, i;

    lock_render();
    LIST_FOR_EACH_ENTRY( st, &g_render_windows, struct xaml_window_render_state, entry )
    {
        if (st->hwnd && IsWindow( st->hwnd ) && st->timer_active != want && n < ARRAY_SIZE( hwnds ))
        {
            st->timer_active = want;
            hwnds[n] = st->hwnd;
            states[n] = want;
            n++;
        }
    }
    unlock_render();

    for (i = 0; i < n; i++)
    {
        if (states[i]) SetTimer( hwnds[i], XAML_RENDER_TIMER_ID, 16, NULL );
        else KillTimer( hwnds[i], XAML_RENDER_TIMER_ID );
    }
}

BOOL xaml_render_download_http_bytes( const WCHAR *uri, BYTE **out_data, UINT32 *out_len )
{
    HMODULE mod;
    BYTE *buf = NULL;
    DWORD buf_len = 0, buf_cap = 0;
    BOOL ok = FALSE;

    if (!uri || !*uri || !out_data || !out_len) return FALSE;
    *out_data = NULL;
    *out_len = 0;

    mod = LoadLibraryW( L"winhttp.dll" );
    if (!mod)
    {
        WARN( "winhttp.dll unavailable for %s\n", debugstr_w( uri ) );
        return FALSE;
    }

    {
        pfn_WinHttpOpen fn_open = (pfn_WinHttpOpen)GetProcAddress( mod, "WinHttpOpen" );
        pfn_WinHttpCrackUrl fn_crack = (pfn_WinHttpCrackUrl)GetProcAddress( mod, "WinHttpCrackUrl" );
        pfn_WinHttpConnect fn_conn = (pfn_WinHttpConnect)GetProcAddress( mod, "WinHttpConnect" );
        pfn_WinHttpOpenRequest fn_req = (pfn_WinHttpOpenRequest)GetProcAddress( mod, "WinHttpOpenRequest" );
        pfn_WinHttpAddRequestHeaders fn_hdr = (pfn_WinHttpAddRequestHeaders)GetProcAddress( mod, "WinHttpAddRequestHeaders" );
        pfn_WinHttpSendRequest fn_send = (pfn_WinHttpSendRequest)GetProcAddress( mod, "WinHttpSendRequest" );
        pfn_WinHttpReceiveResponse fn_recv = (pfn_WinHttpReceiveResponse)GetProcAddress( mod, "WinHttpReceiveResponse" );
        pfn_WinHttpQueryHeaders fn_qhdr = (pfn_WinHttpQueryHeaders)GetProcAddress( mod, "WinHttpQueryHeaders" );
        pfn_WinHttpReadData fn_read = (pfn_WinHttpReadData)GetProcAddress( mod, "WinHttpReadData" );
        pfn_WinHttpCloseHandle fn_close = (pfn_WinHttpCloseHandle)GetProcAddress( mod, "WinHttpCloseHandle" );

        if (fn_open && fn_crack && fn_conn && fn_req && fn_send && fn_recv && fn_read && fn_close)
        {
            URL_COMPONENTSW uc;
            WCHAR host[256], path[2048];
            memset( &uc, 0, sizeof(uc) );
            uc.dwStructSize = sizeof(uc);
            uc.lpszHostName = host;
            uc.dwHostNameLength = ARRAY_SIZE( host );
            uc.lpszUrlPath = path;
            uc.dwUrlPathLength = ARRAY_SIZE( path );

            if (fn_crack( uri, 0, 0, &uc ))
            {
                HINTERNET hses = fn_open( L"KombuchaXaml/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0 );
                if (hses)
                {
                    HINTERNET hcon = fn_conn( hses, host, uc.nPort, 0 );
                    if (hcon)
                    {
                        DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
                        HINTERNET hreq = fn_req( hcon, L"GET", path[0] ? path : L"/", NULL, NULL, NULL, flags );
                        if (hreq)
                        {
                            if (fn_hdr)
                                fn_hdr( hreq, L"Accept: image/png, image/jpeg, image/gif, image/bmp, */*\r\n",
                                        (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE );
                            if (fn_send( hreq, NULL, 0, NULL, 0, 0, 0 ) && fn_recv( hreq, NULL ))
                            {
                                DWORD status_code = 200, sc_sz = sizeof(status_code);
                                if (fn_qhdr)
                                    fn_qhdr( hreq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                             WINHTTP_HEADER_NAME_BY_INDEX, &status_code, &sc_sz, WINHTTP_NO_HEADER_INDEX );
                                if (status_code >= 200 && status_code < 300)
                                {
                                    BYTE chunk[16384];
                                    DWORD got = 0;
                                    while (fn_read( hreq, chunk, sizeof(chunk), &got ) && got > 0)
                                    {
                                        if (buf_len + got > 16 * 1024 * 1024) break;
                                        if (buf_len + got > buf_cap)
                                        {
                                            DWORD nc = buf_cap ? buf_cap * 2 : 32768;
                                            BYTE *nb;
                                            while (nc < buf_len + got) nc *= 2;
                                            nb = realloc( buf, nc );
                                            if (!nb) break;
                                            buf = nb; buf_cap = nc;
                                        }
                                        memcpy( buf + buf_len, chunk, got );
                                        buf_len += got;
                                    }
                                    if (buf && buf_len > 0) ok = TRUE;
                                }
                                else
                                {
                                    WARN( "HTTP image %s returned status %lu\n", debugstr_w( uri ), status_code );
                                }
                            }
                            else
                            {
                                WARN( "WinHttpSend/Receive failed for %s (err=%lu)\n", debugstr_w( uri ), GetLastError() );
                            }
                            fn_close( hreq );
                        }
                        fn_close( hcon );
                    }
                    fn_close( hses );
                }
            }
            else
            {
                WARN( "WinHttpCrackUrl failed for %s (err=%lu)\n", debugstr_w( uri ), GetLastError() );
            }
        }
    }
    FreeLibrary( mod );

    if (ok)
    {
        *out_data = buf;
        *out_len = buf_len;
        return TRUE;
    }
    free( buf );
    return FALSE;
}

static BOOL decode_wic_frame_to_pbgra( IWICImagingFactory *wic, IWICBitmapFrameDecode *frame,
                                       UINT32 decode_w, UINT32 decode_h,
                                       BYTE **out_pixels, UINT32 *out_w, UINT32 *out_h )
{
    IWICBitmapSource *src = (IWICBitmapSource *)frame;
    IWICBitmapScaler *scaler = NULL;
    IWICFormatConverter *conv = NULL;
    UINT32 w = 0, h = 0;
    BOOL ok = FALSE;

    if (FAILED(IWICBitmapFrameDecode_GetSize( frame, &w, &h )) || !w || !h)
        return FALSE;

    if (decode_w > 0 || decode_h > 0)
    {
        UINT32 tw = decode_w, th = decode_h;
        if (tw > 0 && th == 0) th = (UINT32)((UINT64)h * tw / w);
        else if (th > 0 && tw == 0) tw = (UINT32)((UINT64)w * th / h);
        if (tw == 0) tw = 1;
        if (th == 0) th = 1;
        if (tw > 4096) tw = 4096;
        if (th > 4096) th = 4096;
        if ((tw != w || th != h) && SUCCEEDED(IWICImagingFactory_CreateBitmapScaler( wic, &scaler )) && scaler)
        {
            if (SUCCEEDED(IWICBitmapScaler_Initialize( scaler, src, tw, th, WICBitmapInterpolationModeLinear )))
                src = (IWICBitmapSource *)scaler;
            else
            {
                IWICBitmapScaler_Release( scaler );
                scaler = NULL;
            }
        }
    }

    if (SUCCEEDED(IWICImagingFactory_CreateFormatConverter( wic, &conv )) && conv)
    {
        if (SUCCEEDED(IWICFormatConverter_Initialize(
                conv, src, &local_GUID_WICPixelFormat32bppPBGRA,
                WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom )))
        {
            if (SUCCEEDED(IWICFormatConverter_GetSize( conv, &w, &h )) &&
                w > 0 && h > 0 && w <= 4096 && h <= 4096)
            {
                UINT32 stride = w * 4;
                BYTE *pixels = malloc( (size_t)stride * h );
                if (pixels && SUCCEEDED(IWICFormatConverter_CopyPixels( conv, NULL, stride, stride * h, pixels )))
                {
                    *out_pixels = pixels;
                    *out_w = w;
                    *out_h = h;
                    ok = TRUE;
                }
                else
                {
                    free( pixels );
                }
            }
        }
        IWICFormatConverter_Release( conv );
    }
    if (scaler) IWICBitmapScaler_Release( scaler );
    return ok;
}

BOOL xaml_render_decode_wic_bytes( const BYTE *data, UINT32 len, UINT32 decode_w, UINT32 decode_h,
                                   BYTE **out_pixels, UINT32 *out_w, UINT32 *out_h )
{
    IWICImagingFactory *wic = NULL;
    IWICStream *stream = NULL;
    IWICBitmapDecoder *dec = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    BOOL ok = FALSE;
    HRESULT hr;

    if (!data || !len || !out_pixels || !out_w || !out_h) return FALSE;
    *out_pixels = NULL;
    *out_w = 0;
    *out_h = 0;

    hr = CoCreateInstance( &local_CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                           &local_IID_IWICImagingFactory, (void **)&wic );
    if (FAILED(hr) || !wic)
    {
        WARN( "WIC CoCreateInstance failed: %#lx\n", hr );
        return FALSE;
    }

    if (SUCCEEDED(IWICImagingFactory_CreateStream( wic, &stream )) && stream)
    {
        if (SUCCEEDED(IWICStream_InitializeFromMemory( stream, (BYTE *)data, len )))
        {
            hr = IWICImagingFactory_CreateDecoderFromStream(
                wic, (IStream *)stream, NULL, WICDecodeMetadataCacheOnLoad, &dec );
            if (SUCCEEDED(hr) && dec)
            {
                if (SUCCEEDED(IWICBitmapDecoder_GetFrame( dec, 0, &frame )) && frame)
                {
                    ok = decode_wic_frame_to_pbgra( wic, frame, decode_w, decode_h, out_pixels, out_w, out_h );
                    IWICBitmapFrameDecode_Release( frame );
                }
                IWICBitmapDecoder_Release( dec );
            }
            else
            {
                WARN( "WIC CreateDecoderFromStream failed (%#lx, len=%u, magic=%02x %02x %02x %02x %02x %02x %02x %02x)\n",
                      hr, len,
                      len > 0 ? data[0] : 0, len > 1 ? data[1] : 0,
                      len > 2 ? data[2] : 0, len > 3 ? data[3] : 0,
                      len > 8 ? data[8] : 0, len > 9 ? data[9] : 0,
                      len > 10 ? data[10] : 0, len > 11 ? data[11] : 0 );
            }
        }
        IWICStream_Release( stream );
    }
    IWICImagingFactory_Release( wic );
    return ok;
}

BOOL xaml_render_decode_wic_file( const WCHAR *path, UINT32 decode_w, UINT32 decode_h,
                                  BYTE **out_pixels, UINT32 *out_w, UINT32 *out_h )
{
    IWICImagingFactory *wic = NULL;
    IWICBitmapDecoder *dec = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    BOOL ok = FALSE;
    HRESULT hr;

    if (!path || !*path || !out_pixels || !out_w || !out_h) return FALSE;
    *out_pixels = NULL;
    *out_w = 0;
    *out_h = 0;

    hr = CoCreateInstance( &local_CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                           &local_IID_IWICImagingFactory, (void **)&wic );
    if (FAILED(hr) || !wic) return FALSE;

    hr = IWICImagingFactory_CreateDecoderFromFilename(
        wic, path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &dec );
    if (SUCCEEDED(hr) && dec)
    {
        if (SUCCEEDED(IWICBitmapDecoder_GetFrame( dec, 0, &frame )) && frame)
        {
            ok = decode_wic_frame_to_pbgra( wic, frame, decode_w, decode_h, out_pixels, out_w, out_h );
            IWICBitmapFrameDecode_Release( frame );
        }
        IWICBitmapDecoder_Release( dec );
    }
    else
    {
        WARN( "WIC CreateDecoderFromFilename(%s) failed: %#lx\n", debugstr_w( path ), hr );
    }
    IWICImagingFactory_Release( wic );
    return ok;
}

struct xaml_http_dl_task
{
    WCHAR *uri;
    HWND hwnd;
};

static DWORD WINAPI xaml_http_image_download_thread( void *param )
{
    struct xaml_http_dl_task *task = param;
    BYTE *buf = NULL, *pixels = NULL;
    UINT32 buf_len = 0, img_w = 0, img_h = 0;
    BOOL ok = FALSE;

    CoInitializeEx( NULL, COINIT_MULTITHREADED );

    if (xaml_render_download_http_bytes( task->uri, &buf, &buf_len ) && buf && buf_len > 0)
        ok = xaml_render_decode_wic_bytes( buf, buf_len, 0, 0, &pixels, &img_w, &img_h );
    free( buf );

    lock_render();
    {
        struct xaml_http_image_entry *he;
        LIST_FOR_EACH_ENTRY( he, &g_http_images, struct xaml_http_image_entry, entry )
        {
            if (!wcscmp( he->uri, task->uri ))
            {
                if (ok && pixels)
                {
                    he->pixels = pixels;
                    he->width = img_w;
                    he->height = img_h;
                    he->failed = FALSE;
                    pixels = NULL;
                }
                else
                {
                    he->failed = TRUE;
                }
                he->done = TRUE;
                break;
            }
        }
    }
    unlock_render();
    free( pixels );

    if (ok && task->hwnd && IsWindow( task->hwnd ))
        InvalidateRect( task->hwnd, NULL, FALSE );

    free( task->uri );
    free( task );
    CoUninitialize();
    return 0;
}

static void clear_bitmap_cache( struct xaml_window_render_state *state )
{
    struct xaml_bitmap_cache_entry *e, *next;
    struct xaml_mem_bitmap_entry *me, *mnext;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &state->bitmap_cache, struct xaml_bitmap_cache_entry, entry )
    {
        list_remove( &e->entry );
        if (e->bitmap) ID2D1Bitmap_Release( e->bitmap );
        free( e->uri );
        free( e );
    }
    LIST_FOR_EACH_ENTRY_SAFE( me, mnext, &state->mem_bitmap_cache, struct xaml_mem_bitmap_entry, entry )
    {
        list_remove( &me->entry );
        if (me->bitmap) ID2D1Bitmap_Release( me->bitmap );
        free( me );
    }
}

static void release_swapchain_cache( struct xaml_window_render_state *state )
{
    if (state->sc_bitmap) { ID2D1Bitmap_Release( state->sc_bitmap ); state->sc_bitmap = NULL; }
    if (state->sc_staging) { ID3D11Texture2D_Release( state->sc_staging ); state->sc_staging = NULL; }
    if (state->sc_staging_dev) { ID3D11Device_Release( state->sc_staging_dev ); state->sc_staging_dev = NULL; }
    free( state->sc_swizzle_buf );
    state->sc_swizzle_buf = NULL;
    state->sc_swizzle_cap = 0;
    state->sc_staging_w = state->sc_staging_h = 0;
    state->sc_staging_fmt = DXGI_FORMAT_UNKNOWN;
    state->sc_bitmap_w = state->sc_bitmap_h = 0;
    state->sc_last_frame_id = 0;
    state->sc_last_swapchain = NULL;
}

static void release_window_rt( struct xaml_window_render_state *state )
{
    UINT32 i;
    release_swapchain_cache( state );
    clear_bitmap_cache( state );
    for (i = 0; i < ARRAY_SIZE( state->solid_brushes ); i++)
    {
        if (state->solid_brushes[i])
        {
            ID2D1SolidColorBrush_Release( state->solid_brushes[i] );
            state->solid_brushes[i] = NULL;
        }
    }
    state->solid_brush_next = 0;
    if (state->rt)
    {
        ID2D1HwndRenderTarget_Release( state->rt );
        state->rt = NULL;
    }
    state->rt_width = 0;
    state->rt_height = 0;
}

static struct xaml_window_render_state *find_render_state( struct xaml_window *win )
{
    struct xaml_window_render_state *st;
    if (!win) return NULL;
    lock_render();
    LIST_FOR_EACH_ENTRY( st, &g_render_windows, struct xaml_window_render_state, entry )
    {
        if (st->win == win)
        {
            unlock_render();
            return st;
        }
    }
    unlock_render();
    return NULL;
}

/* ============================================================================
 * Theme & Color Helpers
 * ============================================================================ */
static BOOL is_window_dark_theme( struct xaml_window *win )
{
    struct xaml_application *app = xaml_get_current_application();
    if (win && win->content)
    {
        struct xaml_frameworkelement *fe = xaml_frameworkelement_from_inspectable( (IInspectable *)win->content );
        if (fe)
        {
            if (fe->requested_theme == ElementTheme_Dark) return TRUE;
            if (fe->requested_theme == ElementTheme_Light) return FALSE;
        }
    }
    if (app)
        return app->requested_theme == ApplicationTheme_Dark;
    return xaml_get_system_application_theme() == ApplicationTheme_Dark;
}

static D2D1_COLOR_F color_from_winrt( Color c, FLOAT extra_opacity )
{
    D2D1_COLOR_F out;
    out.r = (FLOAT)c.R / 255.0f;
    out.g = (FLOAT)c.G / 255.0f;
    out.b = (FLOAT)c.B / 255.0f;
    out.a = ((FLOAT)c.A / 255.0f) * extra_opacity;
    if (out.a < 0.0f) out.a = 0.0f;
    if (out.a > 1.0f) out.a = 1.0f;
    return out;
}

static D2D1_COLOR_F make_d2d_color( FLOAT r, FLOAT g, FLOAT b, FLOAT a )
{
    D2D1_COLOR_F c;
    c.r = r; c.g = g; c.b = b; c.a = a;
    return c;
}

static D2D1_MATRIX_3X2_F d2d_matrix_identity( void )
{
    D2D1_MATRIX_3X2_F m;
    m._11 = 1.0f; m._12 = 0.0f;
    m._21 = 0.0f; m._22 = 1.0f;
    m._31 = 0.0f; m._32 = 0.0f;
    return m;
}

static D2D1_MATRIX_3X2_F d2d_matrix_multiply( const D2D1_MATRIX_3X2_F *a, const D2D1_MATRIX_3X2_F *b )
{
    D2D1_MATRIX_3X2_F r;
    r._11 = a->_11 * b->_11 + a->_12 * b->_21;
    r._12 = a->_11 * b->_12 + a->_12 * b->_22;
    r._21 = a->_21 * b->_11 + a->_22 * b->_21;
    r._22 = a->_21 * b->_12 + a->_22 * b->_22;
    r._31 = a->_31 * b->_11 + a->_32 * b->_21 + b->_31;
    r._32 = a->_31 * b->_12 + a->_32 * b->_22 + b->_32;
    return r;
}

/* ============================================================================
 * Brush Conversion (SolidColorBrush & LinearGradientBrush)
 * ============================================================================ */
static struct xaml_bitmap_cache_entry *load_cached_bitmap( struct xaml_window_render_state *state,
                                                          ID2D1HwndRenderTarget *rt, const WCHAR *uri );
static BOOL get_or_upload_source_bitmap( struct xaml_window_render_state *state, ID2D1HwndRenderTarget *rt,
                                         IImageSource *src, ID2D1Bitmap **out_bmp, UINT32 *out_w, UINT32 *out_h );
static BOOL get_or_upload_loaded_surface( struct xaml_window_render_state *state, ID2D1HwndRenderTarget *rt,
                                          ILoadedImageSurface *surf, ID2D1Bitmap **out_bmp, UINT32 *out_w, UINT32 *out_h );

static ID2D1Brush *create_d2d_linear_gradient_from_comp( ID2D1HwndRenderTarget *rt,
                                                         ICompositionLinearGradientBrush *clgb,
                                                         const Color *tint_src,
                                                         D2D1_RECT_F bounds, FLOAT total_opacity )
{
    ICompositionGradientBrush *cgb = NULL;
    ICompositionGradientBrush2 *cgb2 = NULL;
    ICompositionColorGradientStopCollection *stops_col = NULL;
    IVector_CompositionColorGradientStop *stops_vec = NULL;
    Vector2 sp = { 0.0f, 0.0f }, ep = { 1.0f, 1.0f };
    CompositionMappingMode mapping = CompositionMappingMode_Relative;
    CompositionGradientExtendMode ext = CompositionGradientExtendMode_Clamp;
    ID2D1LinearGradientBrush *d2d_lin = NULL;
    UINT32 count = 0, i, valid = 0;

    ICompositionLinearGradientBrush_get_StartPoint( clgb, &sp );
    ICompositionLinearGradientBrush_get_EndPoint( clgb, &ep );

    if (SUCCEEDED(ICompositionLinearGradientBrush_QueryInterface( clgb, &IID_ICompositionGradientBrush, (void **)&cgb )) && cgb)
    {
        ICompositionGradientBrush_get_ExtendMode( cgb, &ext );
        ICompositionGradientBrush_get_ColorStops( cgb, &stops_col );
        ICompositionGradientBrush_Release( cgb );
    }
    if (SUCCEEDED(ICompositionLinearGradientBrush_QueryInterface( clgb, &IID_ICompositionGradientBrush2, (void **)&cgb2 )) && cgb2)
    {
        ICompositionGradientBrush2_get_MappingMode( cgb2, &mapping );
        ICompositionGradientBrush2_Release( cgb2 );
    }

    if (stops_col)
    {
        if (SUCCEEDED(ICompositionColorGradientStopCollection_QueryInterface(
                stops_col, &IID_IVector_CompositionColorGradientStop, (void **)&stops_vec )) && stops_vec)
        {
            if (SUCCEEDED(IVector_CompositionColorGradientStop_get_Size( stops_vec, &count )) && count > 0)
            {
                D2D1_GRADIENT_STOP *d2d_stops = calloc( count, sizeof(*d2d_stops) );
                if (d2d_stops)
                {
                    for (i = 0; i < count; i++)
                    {
                        ICompositionColorGradientStop *gs = NULL;
                        if (SUCCEEDED(IVector_CompositionColorGradientStop_GetAt( stops_vec, i, &gs )) && gs)
                        {
                            Color c = { 0, 0, 0, 0 };
                            FLOAT off = 0.0f;
                            ICompositionColorGradientStop_get_Color( gs, &c );
                            ICompositionColorGradientStop_get_Offset( gs, &off );
                            if (tint_src)
                            {
                                Color masked;
                                masked.R = tint_src->R;
                                masked.G = tint_src->G;
                                masked.B = tint_src->B;
                                masked.A = (BYTE)(((UINT32)tint_src->A * (UINT32)c.A) / 255u);
                                c = masked;
                            }
                            d2d_stops[valid].position = off;
                            d2d_stops[valid].color = color_from_winrt( c, 1.0f );
                            valid++;
                            ICompositionColorGradientStop_Release( gs );
                        }
                    }
                    if (valid > 0)
                    {
                        D2D1_EXTEND_MODE ext_mode = D2D1_EXTEND_MODE_CLAMP;
                        ID2D1GradientStopCollection *stop_col = NULL;
                        D2D1_BRUSH_PROPERTIES bprops;
                        if (ext == CompositionGradientExtendMode_Mirror) ext_mode = D2D1_EXTEND_MODE_MIRROR;
                        else if (ext == CompositionGradientExtendMode_Wrap) ext_mode = D2D1_EXTEND_MODE_WRAP;

                        bprops.opacity = total_opacity;
                        bprops.transform = d2d_matrix_identity();

                        if (SUCCEEDED(ID2D1HwndRenderTarget_CreateGradientStopCollection(
                                rt, d2d_stops, valid, D2D1_GAMMA_2_2, ext_mode, &stop_col )) && stop_col)
                        {
                            D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES lprops;
                            FLOAT bw = bounds.right - bounds.left;
                            FLOAT bh = bounds.bottom - bounds.top;
                            if (mapping == CompositionMappingMode_Relative)
                            {
                                lprops.startPoint.x = bounds.left + sp.X * bw;
                                lprops.startPoint.y = bounds.top + sp.Y * bh;
                                lprops.endPoint.x   = bounds.left + ep.X * bw;
                                lprops.endPoint.y   = bounds.top + ep.Y * bh;
                            }
                            else
                            {
                                lprops.startPoint.x = bounds.left + sp.X;
                                lprops.startPoint.y = bounds.top + sp.Y;
                                lprops.endPoint.x   = bounds.left + ep.X;
                                lprops.endPoint.y   = bounds.top + ep.Y;
                            }
                            ID2D1HwndRenderTarget_CreateLinearGradientBrush(
                                rt, &lprops, &bprops, stop_col, &d2d_lin );
                            ID2D1GradientStopCollection_Release( stop_col );
                        }
                    }
                    free( d2d_stops );
                }
            }
            IVector_CompositionColorGradientStop_Release( stops_vec );
        }
        ICompositionColorGradientStopCollection_Release( stops_col );
    }

    return (ID2D1Brush *)d2d_lin;
}

static ID2D1Brush *create_d2d_brush_from_composition_brush_depth( struct xaml_window_render_state *state,
                                                                  ID2D1HwndRenderTarget *rt,
                                                                  ICompositionBrush *comp_brush,
                                                                  D2D1_RECT_F bounds, FLOAT total_opacity, int depth )
{
    ICompositionSurfaceBrush *csb = NULL;
    ICompositionColorBrush *ccb = NULL;
    ICompositionLinearGradientBrush *clgb = NULL;
    ICompositionMaskBrush *cmb = NULL;
    ICompositionNineGridBrush *cnb = NULL;
    ICompositionEffectBrush *ceb = NULL;
    D2D1_BRUSH_PROPERTIES bprops;

    if (!rt || !comp_brush || depth > 6) return NULL;
    bprops.opacity = total_opacity;
    bprops.transform = d2d_matrix_identity();

    if (state && SUCCEEDED(ICompositionBrush_QueryInterface( comp_brush, &IID_ICompositionSurfaceBrush, (void **)&csb )) && csb)
    {
        ICompositionSurface *csurf = NULL;
        ID2D1BitmapBrush *d2d_bb = NULL;
        if (SUCCEEDED(ICompositionSurfaceBrush_get_Surface( csb, &csurf )) && csurf)
        {
            ILoadedImageSurface *lis = NULL;
            if (SUCCEEDED(ICompositionSurface_QueryInterface( csurf, &IID_ILoadedImageSurface, (void **)&lis )) && lis)
            {
                ID2D1Bitmap *bmp = NULL;
                UINT32 pw = 0, ph = 0;
                if (get_or_upload_loaded_surface( state, rt, lis, &bmp, &pw, &ph ) && bmp && pw && ph)
                {
                    D2D1_BITMAP_BRUSH_PROPERTIES bb_props;
                    CompositionStretch cstretch = CompositionStretch_Uniform;
                    FLOAT halign = 0.5f, valign = 0.5f;
                    FLOAT bw = bounds.right - bounds.left;
                    FLOAT bh = bounds.bottom - bounds.top;
                    FLOAT iw = (FLOAT)pw, ih = (FLOAT)ph;

                    ICompositionSurfaceBrush_get_Stretch( csb, &cstretch );
                    ICompositionSurfaceBrush_get_HorizontalAlignmentRatio( csb, &halign );
                    ICompositionSurfaceBrush_get_VerticalAlignmentRatio( csb, &valign );

                    bb_props.extendModeX = D2D1_EXTEND_MODE_CLAMP;
                    bb_props.extendModeY = D2D1_EXTEND_MODE_CLAMP;
                    bb_props.interpolationMode = D2D1_BITMAP_INTERPOLATION_MODE_LINEAR;

                    if (bw > 0.0f && bh > 0.0f)
                    {
                        FLOAT sx = bw / iw, sy = bh / ih, tx = bounds.left, ty = bounds.top;
                        if (cstretch == CompositionStretch_Uniform || cstretch == CompositionStretch_UniformToFill)
                        {
                            FLOAT sc = (cstretch == CompositionStretch_Uniform)
                                ? (sx < sy ? sx : sy) : (sx > sy ? sx : sy);
                            sx = sc; sy = sc;
                            tx = bounds.left + (bw - iw * sc) * halign;
                            ty = bounds.top + (bh - ih * sc) * valign;
                        }
                        else if (cstretch == CompositionStretch_None)
                        {
                            sx = 1.0f; sy = 1.0f;
                            tx = bounds.left + (bw - iw) * halign;
                            ty = bounds.top + (bh - ih) * valign;
                        }
                        bprops.transform._11 = sx; bprops.transform._12 = 0.0f;
                        bprops.transform._21 = 0.0f; bprops.transform._22 = sy;
                        bprops.transform._31 = tx; bprops.transform._32 = ty;
                    }
                    {
                        ICompositionSurfaceBrush2 *csb2 = NULL;
                        if (SUCCEEDED(ICompositionSurfaceBrush_QueryInterface( csb, &IID_ICompositionSurfaceBrush2, (void **)&csb2 )) && csb2)
                        {
                            Vector2 b_anchor = { 0.0f, 0.0f }, b_center = { 0.0f, 0.0f };
                            Vector2 b_offset = { 0.0f, 0.0f }, b_scale = { 1.0f, 1.0f };
                            FLOAT b_rot = 0.0f;
                            Matrix3x2 b_tm = { 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f };
                            D2D1_MATRIX_3X2_F bm = d2d_matrix_identity();

                            ICompositionSurfaceBrush2_get_AnchorPoint( csb2, &b_anchor );
                            ICompositionSurfaceBrush2_get_CenterPoint( csb2, &b_center );
                            ICompositionSurfaceBrush2_get_Offset( csb2, &b_offset );
                            ICompositionSurfaceBrush2_get_Scale( csb2, &b_scale );
                            ICompositionSurfaceBrush2_get_RotationAngle( csb2, &b_rot );
                            ICompositionSurfaceBrush2_get_TransformMatrix( csb2, &b_tm );
                            ICompositionSurfaceBrush2_Release( csb2 );

                            if (b_anchor.X != 0.0f || b_anchor.Y != 0.0f)
                            {
                                D2D1_MATRIX_3X2_F t = d2d_matrix_identity();
                                t._31 = -b_anchor.X * bw;
                                t._32 = -b_anchor.Y * bh;
                                bm = d2d_matrix_multiply( &bm, &t );
                            }
                            if (b_tm.M11 != 1.0f || b_tm.M12 != 0.0f || b_tm.M21 != 0.0f ||
                                b_tm.M22 != 1.0f || b_tm.M31 != 0.0f || b_tm.M32 != 0.0f)
                            {
                                D2D1_MATRIX_3X2_F tm2;
                                tm2._11 = b_tm.M11; tm2._12 = b_tm.M12;
                                tm2._21 = b_tm.M21; tm2._22 = b_tm.M22;
                                tm2._31 = b_tm.M31; tm2._32 = b_tm.M32;
                                bm = d2d_matrix_multiply( &bm, &tm2 );
                            }
                            if (b_scale.X != 1.0f || b_scale.Y != 1.0f || fabsf( b_rot ) > 1e-6f)
                            {
                                D2D1_MATRIX_3X2_F t;
                                if (b_center.X != 0.0f || b_center.Y != 0.0f)
                                {
                                    t = d2d_matrix_identity();
                                    t._31 = -b_center.X; t._32 = -b_center.Y;
                                    bm = d2d_matrix_multiply( &bm, &t );
                                }
                                if (b_scale.X != 1.0f || b_scale.Y != 1.0f)
                                {
                                    t = d2d_matrix_identity();
                                    t._11 = b_scale.X; t._22 = b_scale.Y;
                                    bm = d2d_matrix_multiply( &bm, &t );
                                }
                                if (fabsf( b_rot ) > 1e-6f)
                                {
                                    FLOAT c = cosf( b_rot ), s = sinf( b_rot );
                                    t._11 = c;  t._12 = s;
                                    t._21 = -s; t._22 = c;
                                    t._31 = 0.0f; t._32 = 0.0f;
                                    bm = d2d_matrix_multiply( &bm, &t );
                                }
                                if (b_center.X != 0.0f || b_center.Y != 0.0f)
                                {
                                    t = d2d_matrix_identity();
                                    t._31 = b_center.X; t._32 = b_center.Y;
                                    bm = d2d_matrix_multiply( &bm, &t );
                                }
                            }
                            if (b_offset.X != 0.0f || b_offset.Y != 0.0f)
                            {
                                D2D1_MATRIX_3X2_F t = d2d_matrix_identity();
                                t._31 = b_offset.X; t._32 = b_offset.Y;
                                bm = d2d_matrix_multiply( &bm, &t );
                            }
                            bprops.transform = d2d_matrix_multiply( &bprops.transform, &bm );
                        }
                    }
                    ID2D1HwndRenderTarget_CreateBitmapBrush( rt, bmp, &bb_props, &bprops, &d2d_bb );
                }
                ILoadedImageSurface_Release( lis );
            }
            ICompositionSurface_Release( csurf );
        }
        ICompositionSurfaceBrush_Release( csb );
        if (d2d_bb) return (ID2D1Brush *)d2d_bb;
    }

    if (SUCCEEDED(ICompositionBrush_QueryInterface( comp_brush, &IID_ICompositionColorBrush, (void **)&ccb )) && ccb)
    {
        Color col;
        ID2D1SolidColorBrush *d2d_solid = NULL;
        memset( &col, 0, sizeof(col) );
        if (SUCCEEDED(ICompositionColorBrush_get_Color( ccb, &col )))
        {
            D2D1_COLOR_F d2d_col = color_from_winrt( col, 1.0f );
            ID2D1HwndRenderTarget_CreateSolidColorBrush( rt, &d2d_col, &bprops, &d2d_solid );
        }
        ICompositionColorBrush_Release( ccb );
        if (d2d_solid) return (ID2D1Brush *)d2d_solid;
    }

    if (SUCCEEDED(ICompositionBrush_QueryInterface( comp_brush, &IID_ICompositionLinearGradientBrush, (void **)&clgb )) && clgb)
    {
        ID2D1Brush *d2d_lin = create_d2d_linear_gradient_from_comp( rt, clgb, NULL, bounds, total_opacity );
        ICompositionLinearGradientBrush_Release( clgb );
        if (d2d_lin) return d2d_lin;
    }

    if (SUCCEEDED(ICompositionBrush_QueryInterface( comp_brush, &IID_ICompositionMaskBrush, (void **)&cmb )) && cmb)
    {
        ICompositionBrush *src = NULL, *mask = NULL;
        ID2D1Brush *res = NULL;
        ICompositionMaskBrush_get_Source( cmb, &src );
        ICompositionMaskBrush_get_Mask( cmb, &mask );
        if (src && mask)
        {
            ICompositionColorBrush *src_col = NULL;
            ICompositionLinearGradientBrush *mask_lin = NULL;
            if (SUCCEEDED(ICompositionBrush_QueryInterface( src, &IID_ICompositionColorBrush, (void **)&src_col )) && src_col)
            {
                if (SUCCEEDED(ICompositionBrush_QueryInterface( mask, &IID_ICompositionLinearGradientBrush, (void **)&mask_lin )) && mask_lin)
                {
                    Color col = { 0, 0, 0, 0 };
                    if (SUCCEEDED(ICompositionColorBrush_get_Color( src_col, &col )))
                        res = create_d2d_linear_gradient_from_comp( rt, mask_lin, &col, bounds, total_opacity );
                    ICompositionLinearGradientBrush_Release( mask_lin );
                }
                ICompositionColorBrush_Release( src_col );
            }
        }
        if (!res && src)
            res = create_d2d_brush_from_composition_brush_depth( state, rt, src, bounds, total_opacity, depth + 1 );
        if (mask) ICompositionBrush_Release( mask );
        if (src) ICompositionBrush_Release( src );
        ICompositionMaskBrush_Release( cmb );
        if (res) return res;
    }

    if (SUCCEEDED(ICompositionBrush_QueryInterface( comp_brush, &IID_ICompositionNineGridBrush, (void **)&cnb )) && cnb)
    {
        ICompositionBrush *src = NULL;
        ID2D1Brush *res = NULL;
        if (SUCCEEDED(ICompositionNineGridBrush_get_Source( cnb, &src )) && src)
        {
            res = create_d2d_brush_from_composition_brush_depth( state, rt, src, bounds, total_opacity, depth + 1 );
            ICompositionBrush_Release( src );
        }
        ICompositionNineGridBrush_Release( cnb );
        if (res) return res;
    }

    if (SUCCEEDED(ICompositionBrush_QueryInterface( comp_brush, &IID_ICompositionEffectBrush, (void **)&ceb )) && ceb)
    {
        static const WCHAR *const src_names[] = {
            L"source2", L"Source2", L"imageSource", L"ImageSource", L"image", L"Image",
            L"imageBrush", L"ImageBrush", L"surfaceBrush", L"SurfaceBrush", L"imageSurface", L"ImageSurface",
            L"surface", L"Surface", L"source", L"Source", L"source1", L"Source1",
            L"foreground", L"Foreground", L"foregroundBrush", L"ForegroundBrush",
            L"input", L"Input", L"input1", L"Input1", L"input2", L"Input2",
            L"content", L"Content", L"bitmap", L"Bitmap", L"texture", L"Texture",
            L"overlay", L"Overlay", L"top", L"Top", L"destination", L"Destination",
            L"image1", L"Image1", L"image2", L"Image2", L"sourceA", L"SourceA", L"sourceB", L"SourceB",
            L"primary", L"Primary", L"secondary", L"Secondary",
            L"background", L"Background", L"backgroundBrush", L"BackgroundBrush",
            L"backdrop", L"Backdrop", L"bottom", L"Bottom", L"a", L"A", L"b", L"B", L"0", L"1"
        };
        UINT32 k;
        ID2D1Brush *res = NULL, *fallback_color = NULL;
        for (k = 0; k < ARRAY_SIZE( src_names ) && !res; k++)
        {
            HSTRING hs = NULL;
            if (SUCCEEDED(WindowsCreateString( src_names[k], wcslen( src_names[k] ), &hs )) && hs)
            {
                ICompositionBrush *src = NULL;
                if (SUCCEEDED(ICompositionEffectBrush_GetSourceParameter( ceb, hs, &src )) && src)
                {
                    ICompositionColorBrush *is_col = NULL;
                    ID2D1Brush *cand = create_d2d_brush_from_composition_brush_depth( state, rt, src, bounds, total_opacity, depth + 1 );
                    if (cand)
                    {
                        if (SUCCEEDED(ICompositionBrush_QueryInterface( src, &IID_ICompositionColorBrush, (void **)&is_col )) && is_col)
                        {
                            ICompositionColorBrush_Release( is_col );
                            if (!fallback_color) fallback_color = cand;
                            else ID2D1Brush_Release( cand );
                        }
                        else
                        {
                            res = cand;
                        }
                    }
                    ICompositionBrush_Release( src );
                }
                WindowsDeleteString( hs );
            }
        }
        ICompositionEffectBrush_Release( ceb );
        if (res)
        {
            if (fallback_color) ID2D1Brush_Release( fallback_color );
            return res;
        }
        if (fallback_color) return fallback_color;
    }

    return NULL;
}

static ID2D1Brush *create_d2d_brush_from_composition_brush( struct xaml_window_render_state *state,
                                                            ID2D1HwndRenderTarget *rt,
                                                            ICompositionBrush *comp_brush,
                                                            D2D1_RECT_F bounds, FLOAT total_opacity )
{
    return create_d2d_brush_from_composition_brush_depth( state, rt, comp_brush, bounds, total_opacity, 0 );
}

static ID2D1Brush *get_cached_solid_d2d_brush( struct xaml_window_render_state *state,
                                               ID2D1HwndRenderTarget *rt, D2D1_COLOR_F col, FLOAT opacity )
{
    ID2D1SolidColorBrush *b = NULL;
    if (!rt) return NULL;
    if (col.a * opacity <= 0.001f) return NULL;
    if (state && state->rt == rt)
    {
        UINT32 slot = state->solid_brush_next++ & (ARRAY_SIZE( state->solid_brushes ) - 1);
        b = state->solid_brushes[slot];
        if (!b)
        {
            D2D1_BRUSH_PROPERTIES bp;
            bp.opacity = opacity;
            bp.transform = d2d_matrix_identity();
            if (SUCCEEDED(ID2D1HwndRenderTarget_CreateSolidColorBrush( rt, &col, &bp, &b )) && b)
                state->solid_brushes[slot] = b;
        }
        else
        {
            ID2D1SolidColorBrush_SetColor( b, &col );
            ID2D1SolidColorBrush_SetOpacity( b, opacity );
        }
        if (b) ID2D1SolidColorBrush_AddRef( b );
        return (ID2D1Brush *)b;
    }
    {
        D2D1_BRUSH_PROPERTIES bp;
        bp.opacity = opacity;
        bp.transform = d2d_matrix_identity();
        ID2D1HwndRenderTarget_CreateSolidColorBrush( rt, &col, &bp, &b );
    }
    return (ID2D1Brush *)b;
}

static ID2D1Brush *create_d2d_brush( struct xaml_window_render_state *state, ID2D1HwndRenderTarget *rt,
                                     IBrush *xaml_brush, D2D1_RECT_F bounds, FLOAT extra_opacity )
{
    DOUBLE brush_opacity = 1.0;
    FLOAT total_opacity;
    ISolidColorBrush *solid = NULL;
    ILinearGradientBrush *lin = NULL;
    IImageBrush *img_brush = NULL;
    D2D1_BRUSH_PROPERTIES bprops;

    if (!rt || !xaml_brush) return NULL;

    IBrush_get_Opacity( xaml_brush, &brush_opacity );
    total_opacity = (FLOAT)brush_opacity * extra_opacity;
    if (total_opacity <= 0.001f) return NULL;
    if (total_opacity > 1.0f) total_opacity = 1.0f;

    bprops.opacity = total_opacity;
    bprops.transform = d2d_matrix_identity();

    /* SolidColorBrush */
    if (SUCCEEDED(IBrush_QueryInterface( xaml_brush, &IID_ISolidColorBrush, (void **)&solid )) && solid)
    {
        Color col;
        ID2D1Brush *res = NULL;

        memset( &col, 0, sizeof(col) );
        if (SUCCEEDED(ISolidColorBrush_get_Color( solid, &col )) && col.A > 0)
        {
            D2D1_COLOR_F d2d_col = color_from_winrt( col, 1.0f );
            res = get_cached_solid_d2d_brush( state, rt, d2d_col, total_opacity );
        }
        ISolidColorBrush_Release( solid );
        return res;
    }

    /* LinearGradientBrush */
    if (SUCCEEDED(IBrush_QueryInterface( xaml_brush, &IID_ILinearGradientBrush, (void **)&lin )) && lin)
    {
        IGradientBrush *gb = NULL;
        Point sp = { 0.0f, 0.0f }, ep = { 1.0f, 1.0f };
        BrushMappingMode mapping = BrushMappingMode_RelativeToBoundingBox;
        GradientSpreadMethod spread = GradientSpreadMethod_Pad;
        IVector_GradientStop *stops_vec = NULL;
        ID2D1LinearGradientBrush *d2d_lin = NULL;

        ILinearGradientBrush_get_StartPoint( lin, &sp );
        ILinearGradientBrush_get_EndPoint( lin, &ep );

        if (SUCCEEDED(ILinearGradientBrush_QueryInterface( lin, &IID_IGradientBrush, (void **)&gb )) && gb)
        {
            IGradientBrush_get_MappingMode( gb, &mapping );
            IGradientBrush_get_SpreadMethod( gb, &spread );
            IGradientBrush_get_GradientStops( gb, &stops_vec );
            IGradientBrush_Release( gb );
        }

        if (stops_vec)
        {
            UINT32 count = 0;
            if (SUCCEEDED(IVector_GradientStop_get_Size( stops_vec, &count )) && count > 0)
            {
                D2D1_GRADIENT_STOP *d2d_stops = calloc( count, sizeof(*d2d_stops) );
                if (d2d_stops)
                {
                    UINT32 i, valid = 0;
                    for (i = 0; i < count; i++)
                    {
                        IGradientStop *gs = NULL;
                        if (SUCCEEDED(IVector_GradientStop_GetAt( stops_vec, i, &gs )) && gs)
                        {
                            Color c;
                            DOUBLE off = 0.0;
                            memset( &c, 0, sizeof(c) );
                            IGradientStop_get_Color( gs, &c );
                            IGradientStop_get_Offset( gs, &off );
                            d2d_stops[valid].position = (FLOAT)off;
                            d2d_stops[valid].color = color_from_winrt( c, 1.0f );
                            valid++;
                            IGradientStop_Release( gs );
                        }
                    }

                    if (valid > 0)
                    {
                        D2D1_EXTEND_MODE ext_mode = D2D1_EXTEND_MODE_CLAMP;
                        ID2D1GradientStopCollection *stop_col = NULL;
                        if (spread == GradientSpreadMethod_Reflect) ext_mode = D2D1_EXTEND_MODE_MIRROR;
                        else if (spread == GradientSpreadMethod_Repeat) ext_mode = D2D1_EXTEND_MODE_WRAP;

                        if (SUCCEEDED(ID2D1HwndRenderTarget_CreateGradientStopCollection(
                                rt, d2d_stops, valid, D2D1_GAMMA_2_2, ext_mode, &stop_col )) && stop_col)
                        {
                            D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES lprops;
                            FLOAT bw = bounds.right - bounds.left;
                            FLOAT bh = bounds.bottom - bounds.top;

                            if (mapping == BrushMappingMode_RelativeToBoundingBox)
                            {
                                lprops.startPoint.x = bounds.left + sp.X * bw;
                                lprops.startPoint.y = bounds.top + sp.Y * bh;
                                lprops.endPoint.x   = bounds.left + ep.X * bw;
                                lprops.endPoint.y   = bounds.top + ep.Y * bh;
                            }
                            else
                            {
                                lprops.startPoint.x = sp.X;
                                lprops.startPoint.y = sp.Y;
                                lprops.endPoint.x   = ep.X;
                                lprops.endPoint.y   = ep.Y;
                            }

                            ID2D1HwndRenderTarget_CreateLinearGradientBrush(
                                rt, &lprops, &bprops, stop_col, &d2d_lin );
                            ID2D1GradientStopCollection_Release( stop_col );
                        }
                    }
                    free( d2d_stops );
                }
            }
            IVector_GradientStop_Release( stops_vec );
        }

        ILinearGradientBrush_Release( lin );
        return (ID2D1Brush *)d2d_lin;
    }

    /* ImageBrush */
    if (state && SUCCEEDED(IBrush_QueryInterface( xaml_brush, &IID_IImageBrush, (void **)&img_brush )) && img_brush)
    {
        IImageSource *src = NULL;
        ID2D1BitmapBrush *d2d_bb = NULL;
        if (SUCCEEDED(IImageBrush_get_ImageSource( img_brush, &src )) && src)
        {
            ID2D1Bitmap *bmp = NULL;
            UINT32 pw = 0, ph = 0;
            if (get_or_upload_source_bitmap( state, rt, src, &bmp, &pw, &ph ) && bmp && pw && ph)
            {
                D2D1_BITMAP_BRUSH_PROPERTIES bb_props;
                Stretch stretch = Stretch_Fill;
                ITileBrush *tb = NULL;
                FLOAT bw = bounds.right - bounds.left;
                FLOAT bh = bounds.bottom - bounds.top;
                FLOAT iw = (FLOAT)pw;
                FLOAT ih = (FLOAT)ph;

                if (SUCCEEDED(IBrush_QueryInterface( xaml_brush, &IID_ITileBrush, (void **)&tb )) && tb)
                {
                    ITileBrush_get_Stretch( tb, &stretch );
                    ITileBrush_Release( tb );
                }
                bb_props.extendModeX = D2D1_EXTEND_MODE_CLAMP;
                bb_props.extendModeY = D2D1_EXTEND_MODE_CLAMP;
                bb_props.interpolationMode = D2D1_BITMAP_INTERPOLATION_MODE_LINEAR;

                if (bw > 0.0f && bh > 0.0f)
                {
                    FLOAT sx = bw / iw, sy = bh / ih, tx = bounds.left, ty = bounds.top;
                    if (stretch == Stretch_Uniform || stretch == Stretch_UniformToFill)
                    {
                        FLOAT sc = (stretch == Stretch_Uniform) ? (sx < sy ? sx : sy) : (sx > sy ? sx : sy);
                        sx = sc; sy = sc;
                        tx = bounds.left + (bw - iw * sc) * 0.5f;
                        ty = bounds.top + (bh - ih * sc) * 0.5f;
                    }
                    else if (stretch == Stretch_None)
                    {
                        sx = 1.0f; sy = 1.0f;
                    }
                    bprops.transform._11 = sx; bprops.transform._12 = 0.0f;
                    bprops.transform._21 = 0.0f; bprops.transform._22 = sy;
                    bprops.transform._31 = tx; bprops.transform._32 = ty;
                }
                ID2D1HwndRenderTarget_CreateBitmapBrush( rt, bmp, &bb_props, &bprops, &d2d_bb );
            }
            IImageSource_Release( src );
        }
        IImageBrush_Release( img_brush );
        return (ID2D1Brush *)d2d_bb;
    }

    /* XamlCompositionBrushBase (AcrylicBrush, LoadedImageSurface brush, custom composition brushes) */
    {
        IXamlCompositionBrushBase *xcbb = NULL;
        if (SUCCEEDED(IBrush_QueryInterface( xaml_brush, &IID_IXamlCompositionBrushBase, (void **)&xcbb )) && xcbb)
        {
            IXamlCompositionBrushBaseProtected *prot = NULL;
            ID2D1Brush *comp_d2d = NULL;
            Color col;
            ID2D1SolidColorBrush *d2d_solid = NULL;

            xaml_composition_brush_connect( xaml_brush );

            if (SUCCEEDED(IBrush_QueryInterface( xaml_brush, &IID_IXamlCompositionBrushBaseProtected, (void **)&prot )) && prot)
            {
                ICompositionBrush *cb = NULL;
                if (SUCCEEDED(IXamlCompositionBrushBaseProtected_get_CompositionBrush( prot, &cb )) && cb)
                {
                    comp_d2d = create_d2d_brush_from_composition_brush( state, rt, cb, bounds, total_opacity );
                    ICompositionBrush_Release( cb );
                }
                IXamlCompositionBrushBaseProtected_Release( prot );
            }
            if (!comp_d2d && state)
            {
                ILoadedImageSurface *assoc = xaml_composition_brush_get_surface( xaml_brush );
                if (assoc)
                {
                    ID2D1Bitmap *bmp = NULL;
                    UINT32 pw = 0, ph = 0;
                    if (get_or_upload_loaded_surface( state, rt, assoc, &bmp, &pw, &ph ) && bmp && pw && ph)
                    {
                        D2D1_BITMAP_BRUSH_PROPERTIES bb_props;
                        ID2D1BitmapBrush *d2d_bb = NULL;
                        FLOAT bw = bounds.right - bounds.left;
                        FLOAT bh = bounds.bottom - bounds.top;
                        FLOAT iw = (FLOAT)pw, ih = (FLOAT)ph;
                        bb_props.extendModeX = D2D1_EXTEND_MODE_CLAMP;
                        bb_props.extendModeY = D2D1_EXTEND_MODE_CLAMP;
                        bb_props.interpolationMode = D2D1_BITMAP_INTERPOLATION_MODE_LINEAR;
                        if (bw > 0.0f && bh > 0.0f)
                        {
                            FLOAT sx = bw / iw, sy = bh / ih;
                            FLOAT sc = sx < sy ? sx : sy;
                            bprops.transform._11 = sc; bprops.transform._12 = 0.0f;
                            bprops.transform._21 = 0.0f; bprops.transform._22 = sc;
                            bprops.transform._31 = bounds.left + (bw - iw * sc) * 0.5f;
                            bprops.transform._32 = bounds.top + (bh - ih * sc) * 0.5f;
                        }
                        if (SUCCEEDED(ID2D1HwndRenderTarget_CreateBitmapBrush( rt, bmp, &bb_props, &bprops, &d2d_bb )) && d2d_bb)
                            comp_d2d = (ID2D1Brush *)d2d_bb;
                    }
                    ILoadedImageSurface_Release( assoc );
                }
            }
            if (comp_d2d)
            {
                IXamlCompositionBrushBase_Release( xcbb );
                return comp_d2d;
            }

            memset( &col, 0, sizeof(col) );
            if (SUCCEEDED(IXamlCompositionBrushBase_get_FallbackColor( xcbb, &col )) && col.A > 0)
            {
                D2D1_COLOR_F d2d_col = color_from_winrt( col, 1.0f );
                ID2D1HwndRenderTarget_CreateSolidColorBrush( rt, &d2d_col, &bprops, &d2d_solid );
            }
            else
            {
                IAcrylicBrush *ab = NULL;
                if (SUCCEEDED(IBrush_QueryInterface( xaml_brush, &IID_IAcrylicBrush, (void **)&ab )) && ab)
                {
                    Color tc;
                    DOUBLE to = 0.8;
                    memset( &tc, 0, sizeof(tc) );
                    if (SUCCEEDED(IAcrylicBrush_get_TintColor( ab, &tc )))
                    {
                        IAcrylicBrush_get_TintOpacity( ab, &to );
                        if (tc.A > 0 || to > 0.0)
                        {
                            D2D1_COLOR_F d2d_col = color_from_winrt( tc, (FLOAT)to );
                            ID2D1HwndRenderTarget_CreateSolidColorBrush( rt, &d2d_col, &bprops, &d2d_solid );
                        }
                    }
                    IAcrylicBrush_Release( ab );
                }
            }
            IXamlCompositionBrushBase_Release( xcbb );
            if (d2d_solid) return (ID2D1Brush *)d2d_solid;
        }
    }

    return NULL;
}

static ID2D1Brush *create_solid_d2d_brush( ID2D1HwndRenderTarget *rt, D2D1_COLOR_F col )
{
    ID2D1SolidColorBrush *b = NULL;
    if (!rt) return NULL;
    ID2D1HwndRenderTarget_CreateSolidColorBrush( rt, &col, NULL, &b );
    return (ID2D1Brush *)b;
}

/* ============================================================================
 * DirectWrite Text Measurement & Layout Helpers
 * ============================================================================ */
static DWRITE_FONT_STYLE map_font_style( FontStyle st )
{
    switch (st)
    {
    case FontStyle_Oblique: return DWRITE_FONT_STYLE_OBLIQUE;
    case FontStyle_Italic:  return DWRITE_FONT_STYLE_ITALIC;
    default:                return DWRITE_FONT_STYLE_NORMAL;
    }
}

static DWRITE_TEXT_ALIGNMENT map_text_alignment( TextAlignment align )
{
    switch (align)
    {
    case TextAlignment_Center:  return DWRITE_TEXT_ALIGNMENT_CENTER;
    case TextAlignment_Right:   return DWRITE_TEXT_ALIGNMENT_TRAILING;
    case TextAlignment_Justify: return DWRITE_TEXT_ALIGNMENT_JUSTIFIED;
    default:                    return DWRITE_TEXT_ALIGNMENT_LEADING;
    }
}

static DWRITE_WORD_WRAPPING map_word_wrapping( TextWrapping wrap )
{
    switch (wrap)
    {
    case TextWrapping_Wrap:           return DWRITE_WORD_WRAPPING_WRAP;
    case TextWrapping_WrapWholeWords: return DWRITE_WORD_WRAPPING_WHOLE_WORD;
    default:                          return DWRITE_WORD_WRAPPING_NO_WRAP;
    }
}

/* ============================================================================
 * Custom DirectWrite Font Collection Loader (Bundled App Fonts & MDL2 Fallback)
 * ============================================================================ */
struct xaml_font_file_enum
{
    IDWriteFontFileEnumerator IDWriteFontFileEnumerator_iface;
    LONG ref;
    IDWriteFactory *factory;
    WCHAR *path;
    BOOL moved;
    IDWriteFontFile *cur_file;
};

static inline struct xaml_font_file_enum *ffe_from_iface( IDWriteFontFileEnumerator *i )
{ return CONTAINING_RECORD( i, struct xaml_font_file_enum, IDWriteFontFileEnumerator_iface ); }

static HRESULT WINAPI ffe_QI( IDWriteFontFileEnumerator *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &local_IID_IDWriteFontFileEnumerator ))
    { *o = i; InterlockedIncrement( &ffe_from_iface( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ffe_AddRef( IDWriteFontFileEnumerator *i ) { return InterlockedIncrement( &ffe_from_iface( i )->ref ); }
static ULONG WINAPI ffe_Release( IDWriteFontFileEnumerator *i )
{
    struct xaml_font_file_enum *e = ffe_from_iface( i );
    ULONG ref = InterlockedDecrement( &e->ref );
    if (!ref)
    {
        if (e->cur_file) IDWriteFontFile_Release( e->cur_file );
        if (e->factory) IDWriteFactory_Release( e->factory );
        free( e->path );
        free( e );
    }
    return ref;
}
static HRESULT WINAPI ffe_MoveNext( IDWriteFontFileEnumerator *i, BOOL *has_cur )
{
    struct xaml_font_file_enum *e = ffe_from_iface( i );
    if (!has_cur) return E_POINTER;
    *has_cur = FALSE;
    if (e->cur_file) { IDWriteFontFile_Release( e->cur_file ); e->cur_file = NULL; }
    if (!e->moved && e->path && e->factory)
    {
        e->moved = TRUE;
        if (SUCCEEDED(IDWriteFactory_CreateFontFileReference( e->factory, e->path, NULL, &e->cur_file )) && e->cur_file)
            *has_cur = TRUE;
    }
    return S_OK;
}
static HRESULT WINAPI ffe_GetCurrentFontFile( IDWriteFontFileEnumerator *i, IDWriteFontFile **file )
{
    struct xaml_font_file_enum *e = ffe_from_iface( i );
    if (!file) return E_POINTER;
    *file = e->cur_file;
    if (!*file) return E_FAIL;
    IDWriteFontFile_AddRef( *file );
    return S_OK;
}
static const IDWriteFontFileEnumeratorVtbl ffe_vtbl =
{ ffe_QI, ffe_AddRef, ffe_Release, ffe_MoveNext, ffe_GetCurrentFontFile };

static HRESULT WINAPI fcl_QI( IDWriteFontCollectionLoader *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &local_IID_IDWriteFontCollectionLoader ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI fcl_AddRef( IDWriteFontCollectionLoader *i ) { return 2; }
static ULONG WINAPI fcl_Release( IDWriteFontCollectionLoader *i ) { return 1; }
static HRESULT WINAPI fcl_CreateEnumeratorFromKey( IDWriteFontCollectionLoader *i, IDWriteFactory *factory,
                                                   const void *key, UINT32 key_size,
                                                   IDWriteFontFileEnumerator **out )
{
    struct xaml_font_file_enum *e;
    if (!out || !key || key_size < sizeof(WCHAR)) return E_INVALIDARG;
    *out = NULL;
    e = calloc( 1, sizeof(*e) );
    if (!e) return E_OUTOFMEMORY;
    e->IDWriteFontFileEnumerator_iface.lpVtbl = &ffe_vtbl;
    e->ref = 1;
    e->factory = factory;
    IDWriteFactory_AddRef( factory );
    e->path = malloc( key_size + sizeof(WCHAR) );
    if (!e->path) { IDWriteFactory_Release( factory ); free( e ); return E_OUTOFMEMORY; }
    memcpy( e->path, key, key_size );
    e->path[key_size / sizeof(WCHAR)] = 0;
    *out = &e->IDWriteFontFileEnumerator_iface;
    return S_OK;
}
static const IDWriteFontCollectionLoaderVtbl fcl_vtbl =
{ fcl_QI, fcl_AddRef, fcl_Release, fcl_CreateEnumeratorFromKey };
static IDWriteFontCollectionLoader g_font_loader = { &fcl_vtbl };
static BOOL g_font_loader_registered = FALSE;

struct xaml_custom_font_entry
{
    struct list entry;
    WCHAR *path;
    WCHAR family_name[128];
    IDWriteFontCollection *collection;
    BOOL is_mdl2_fallback;
};
static struct list g_custom_fonts = LIST_INIT( g_custom_fonts );
static BOOL g_bundled_fonts_scanned = FALSE;

static struct xaml_custom_font_entry *load_custom_font_file( IDWriteFactory *dwrite, const WCHAR *disk_path )
{
    struct xaml_custom_font_entry *cur, *entry = NULL;
    IDWriteFontCollection *col = NULL;
    IDWriteFontFamily *ff = NULL;
    IDWriteLocalizedStrings *names = NULL;
    WCHAR fam_buf[128] = { 0 };
    HRESULT hr;

    if (!dwrite || !disk_path || !*disk_path) return NULL;

    lock_render();
    LIST_FOR_EACH_ENTRY( cur, &g_custom_fonts, struct xaml_custom_font_entry, entry )
    {
        if (!_wcsicmp( cur->path, disk_path ))
        {
            unlock_render();
            return cur;
        }
    }
    if (!g_font_loader_registered)
    {
        g_font_loader_registered = TRUE;
        IDWriteFactory_RegisterFontCollectionLoader( dwrite, &g_font_loader );
    }
    unlock_render();

    if (GetFileAttributesW( disk_path ) == INVALID_FILE_ATTRIBUTES) return NULL;

    hr = IDWriteFactory_CreateCustomFontCollection( dwrite, &g_font_loader, disk_path,
                                                    (UINT32)((wcslen( disk_path ) + 1) * sizeof(WCHAR)), &col );
    if (FAILED(hr) || !col)
    {
        WARN( "CreateCustomFontCollection(%s) failed: %#lx\n", debugstr_w( disk_path ), hr );
        return NULL;
    }

    if (IDWriteFontCollection_GetFontFamilyCount( col ) > 0 &&
        SUCCEEDED(IDWriteFontCollection_GetFontFamily( col, 0, &ff )) && ff)
    {
        if (SUCCEEDED(IDWriteFontFamily_GetFamilyNames( ff, &names )) && names)
        {
            UINT32 idx = 0;
            BOOL exists = FALSE;
            if (FAILED(IDWriteLocalizedStrings_FindLocaleName( names, L"en-us", &idx, &exists )) || !exists)
                idx = 0;
            IDWriteLocalizedStrings_GetString( names, idx, fam_buf, ARRAY_SIZE( fam_buf ) );
            IDWriteLocalizedStrings_Release( names );
        }
        IDWriteFontFamily_Release( ff );
    }

    if (!fam_buf[0])
    {
        IDWriteFontCollection_Release( col );
        return NULL;
    }

    entry = calloc( 1, sizeof(*entry) );
    if (!entry) { IDWriteFontCollection_Release( col ); return NULL; }
    entry->path = wcsdup( disk_path );
    lstrcpynW( entry->family_name, fam_buf, ARRAY_SIZE( entry->family_name ) );
    entry->collection = col;
    if (wcsstr( disk_path, L"MDL2" ) || wcsstr( disk_path, L"mdl2" ) ||
        wcsstr( disk_path, L"Fluent" ) || wcsstr( disk_path, L"SegoeIcons" ))
        entry->is_mdl2_fallback = TRUE;

    TRACE( "Loaded bundled font %s -> family %s (mdl2=%d)\n",
           debugstr_w( disk_path ), debugstr_w( fam_buf ), entry->is_mdl2_fallback );

    lock_render();
    list_add_tail( &g_custom_fonts, &entry->entry );
    unlock_render();
    return entry;
}

static void scan_font_dir( IDWriteFactory *dwrite, const WCHAR *dir )
{
    WCHAR pattern[MAX_PATH * 2];
    WIN32_FIND_DATAW fd;
    HANDLE hf;

    swprintf( pattern, ARRAY_SIZE( pattern ), L"%ls\\*.ttf", dir );
    hf = FindFirstFileW( pattern, &fd );
    if (hf != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            {
                WCHAR full[MAX_PATH * 2];
                swprintf( full, ARRAY_SIZE( full ), L"%ls\\%ls", dir, fd.cFileName );
                load_custom_font_file( dwrite, full );
            }
        } while (FindNextFileW( hf, &fd ));
        FindClose( hf );
    }
}

static void ensure_bundled_fonts_scanned( IDWriteFactory *dwrite )
{
    WCHAR exe_dir[MAX_PATH], sub[MAX_PATH * 2];
    WCHAR *slash;
    WIN32_FIND_DATAW fd;
    HANDLE hf;

    if (g_bundled_fonts_scanned || !dwrite) return;
    g_bundled_fonts_scanned = TRUE;

    if (!GetModuleFileNameW( NULL, exe_dir, ARRAY_SIZE( exe_dir ) )) return;
    slash = wcsrchr( exe_dir, '\\' );
    if (slash) *slash = 0;
    else return;

    scan_font_dir( dwrite, exe_dir );
    swprintf( sub, ARRAY_SIZE( sub ), L"%ls\\Fonts", exe_dir );
    scan_font_dir( dwrite, sub );
    swprintf( sub, ARRAY_SIZE( sub ), L"%ls\\Assets\\Fonts", exe_dir );
    scan_font_dir( dwrite, sub );

    /* Also scan 1-level subdirectories for <SubDir>\Fonts\*.ttf (e.g. WinStore.Resources\Fonts) */
    swprintf( sub, ARRAY_SIZE( sub ), L"%ls\\*", exe_dir );
    hf = FindFirstFileW( sub, &fd );
    if (hf != INVALID_HANDLE_VALUE)
    {
        do
        {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                wcscmp( fd.cFileName, L"." ) && wcscmp( fd.cFileName, L".." ))
            {
                WCHAR fdir[MAX_PATH * 2];
                swprintf( fdir, ARRAY_SIZE( fdir ), L"%ls\\%ls\\Fonts", exe_dir, fd.cFileName );
                if (GetFileAttributesW( fdir ) != INVALID_FILE_ATTRIBUTES)
                    scan_font_dir( dwrite, fdir );
            }
        } while (FindNextFileW( hf, &fd ));
        FindClose( hf );
    }
}

static BOOL text_has_pua_glyphs( const WCHAR *text, UINT32 len )
{
    UINT32 i;
    if (!text) return FALSE;
    for (i = 0; i < len; i++)
    {
        if (text[i] >= 0xE000 && text[i] <= 0xF8FF) return TRUE;
    }
    return FALSE;
}

static BOOL font_collection_has_char( IDWriteFontCollection *col, const WCHAR *family, UINT32 cp )
{
    UINT32 idx = 0;
    BOOL exists = FALSE, has_char = FALSE;
    IDWriteFontFamily *ff = NULL;
    IDWriteFont *font = NULL;

    if (!col || !family || !*family) return FALSE;
    if (FAILED(IDWriteFontCollection_FindFamilyName( col, family, &idx, &exists )) || !exists)
        return FALSE;
    if (SUCCEEDED(IDWriteFontCollection_GetFontFamily( col, idx, &ff )) && ff)
    {
        if (SUCCEEDED(IDWriteFontFamily_GetFirstMatchingFont( ff, DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font )) && font)
        {
            IDWriteFont_HasCharacter( font, cp, &has_char );
            IDWriteFont_Release( font );
        }
        IDWriteFontFamily_Release( ff );
    }
    return has_char;
}

/* Small caches for font resolution, IDWriteTextFormat, and text measurement */
#define FONT_RESOLVE_CACHE_SIZE 128
struct xaml_font_resolve_cache_entry
{
    BOOL valid;
    WCHAR input_fam[160];
    UINT32 pua_cp;
    WCHAR resolved_fam[128];
    IDWriteFontCollection *col;
    BOOL has_pua_glyph;
    BOOL ret;
};
static struct xaml_font_resolve_cache_entry g_font_resolve_cache[FONT_RESOLVE_CACHE_SIZE];
static UINT32 g_font_resolve_cache_next = 0;

#define DWRITE_FMT_CACHE_SIZE 64
struct xaml_dwrite_fmt_cache_entry
{
    BOOL valid;
    WCHAR fam[128];
    IDWriteFontCollection *col;
    FLOAT size;
    DWRITE_FONT_WEIGHT weight;
    DWRITE_FONT_STYLE style;
    TextAlignment halign;
    DWRITE_PARAGRAPH_ALIGNMENT valign;
    TextWrapping wrapping;
    IDWriteTextFormat *fmt;
};
static struct xaml_dwrite_fmt_cache_entry g_dwrite_fmt_cache[DWRITE_FMT_CACHE_SIZE];
static UINT32 g_dwrite_fmt_cache_next = 0;

#define MEASURE_TEXT_CACHE_SIZE 256
struct xaml_measure_text_cache_entry
{
    BOOL valid;
    UINT32 hash;
    UINT32 text_len;
    WCHAR text[128];
    WCHAR fam[96];
    FLOAT size;
    UINT16 weight;
    FontStyle style;
    FLOAT mw;
    TextWrapping wrap;
    Size result;
};
static struct xaml_measure_text_cache_entry g_measure_text_cache[MEASURE_TEXT_CACHE_SIZE];

static UINT32 render_fnv1a_wstr( UINT32 h, const WCHAR *s, UINT32 len )
{
    UINT32 i;
    if (!s) return h;
    for (i = 0; i < len; i++) { h ^= (UINT32)s[i]; h *= 16777619u; }
    return h;
}

static BOOL resolve_dwrite_font_uncached( IDWriteFactory *dwrite, const WCHAR *font_family, const WCHAR *text, UINT32 len,
                                          WCHAR *out_fam, DWORD out_cch, IDWriteFontCollection **out_col, BOOL *out_has_pua_glyph )
{
    IDWriteFontCollection *sys_col = NULL;
    const WCHAR *p = (font_family && *font_family) ? font_family : L"Segoe UI";
    BOOL has_pua = text_has_pua_glyphs( text, len );
    UINT32 pua_cp = (has_pua && text && len > 0) ? (UINT32)text[0] : 0;
    BOOL wants_icon_font = FALSE;

    *out_col = NULL;
    out_fam[0] = 0;
    if (out_has_pua_glyph) *out_has_pua_glyph = !has_pua;

    ensure_bundled_fonts_scanned( dwrite );
    IDWriteFactory_GetSystemFontCollection( dwrite, &sys_col, FALSE );

    /* Iterate comma-separated candidates in font_family */
    while (*p)
    {
        WCHAR cand[512];
        UINT32 clen = 0;
        const WCHAR *hash;

        while (*p == ' ' || *p == '\t' || *p == ',') p++;
        if (!*p) break;
        while (*p && *p != ',' && clen + 1 < ARRAY_SIZE( cand ))
            cand[clen++] = *p++;
        while (clen > 0 && (cand[clen - 1] == ' ' || cand[clen - 1] == '\t'))
            clen--;
        cand[clen] = 0;
        if (!clen) continue;

        /* Case 1: URI/path#FamilyName syntax (e.g. /WinStore.Resources/Fonts/StoreIcons.ttf#StoreIcons) */
        hash = wcschr( cand, '#' );
        if (hash)
        {
            WCHAR path_part[512], disk_path[MAX_PATH * 2];
            const WCHAR *fam_part = hash + 1;
            size_t plen = (size_t)(hash - cand);
            struct xaml_custom_font_entry *ce = NULL;

            if (plen < ARRAY_SIZE( path_part ))
            {
                memcpy( path_part, cand, plen * sizeof(WCHAR) );
                path_part[plen] = 0;
                if (xaml_render_resolve_uri_to_path( path_part, disk_path, ARRAY_SIZE( disk_path ) ))
                    ce = load_custom_font_file( dwrite, disk_path );
                if (!ce)
                {
                    /* Fallback: match by filename or family name in already-scanned bundled fonts */
                    const WCHAR *fname = wcsrchr( path_part, '/' );
                    if (!fname) fname = wcsrchr( path_part, '\\' );
                    fname = fname ? fname + 1 : path_part;
                    lock_render();
                    {
                        struct xaml_custom_font_entry *cur;
                        LIST_FOR_EACH_ENTRY( cur, &g_custom_fonts, struct xaml_custom_font_entry, entry )
                        {
                            const WCHAR *cf = wcsrchr( cur->path, '\\' );
                            cf = cf ? cf + 1 : cur->path;
                            if (!_wcsicmp( cf, fname ) || (*fam_part && !_wcsicmp( cur->family_name, fam_part )))
                            {
                                ce = cur;
                                break;
                            }
                        }
                    }
                    unlock_render();
                }
                if (ce && ce->collection)
                {
                    UINT32 idx = 0;
                    BOOL exists = FALSE;
                    const WCHAR *use_fam;
                    if (*fam_part && SUCCEEDED(IDWriteFontCollection_FindFamilyName( ce->collection, fam_part, &idx, &exists )) && exists)
                        use_fam = fam_part;
                    else
                        use_fam = ce->family_name;
                    if (!pua_cp || font_collection_has_char( ce->collection, use_fam, pua_cp ))
                    {
                        lstrcpynW( out_fam, use_fam, out_cch );
                        *out_col = ce->collection;
                        IDWriteFontCollection_AddRef( *out_col );
                        if (out_has_pua_glyph) *out_has_pua_glyph = TRUE;
                        if (sys_col) IDWriteFontCollection_Release( sys_col );
                        return TRUE;
                    }
                }
            }
            continue;
        }

        if (!_wcsicmp( cand, L"Segoe Fluent Icons" ) || !_wcsicmp( cand, L"Segoe MDL2 Assets" ) ||
            !_wcsicmp( cand, L"Segoe UI Symbol" ) || wcsstr( cand, L"MDL2" ) || wcsstr( cand, L"Icons" ))
            wants_icon_font = TRUE;

        /* Case 2: Check system font collection */
        if (sys_col)
        {
            UINT32 idx = 0;
            BOOL exists = FALSE;
            if (SUCCEEDED(IDWriteFontCollection_FindFamilyName( sys_col, cand, &idx, &exists )) && exists)
            {
                if (!pua_cp || font_collection_has_char( sys_col, cand, pua_cp ))
                {
                    lstrcpynW( out_fam, cand, out_cch );
                    *out_col = NULL;
                    if (out_has_pua_glyph) *out_has_pua_glyph = TRUE;
                    IDWriteFontCollection_Release( sys_col );
                    return TRUE;
                }
            }
        }

        /* Case 3: Check auto-discovered app-bundled fonts by family name */
        lock_render();
        {
            struct xaml_custom_font_entry *cur;
            LIST_FOR_EACH_ENTRY( cur, &g_custom_fonts, struct xaml_custom_font_entry, entry )
            {
                if (!_wcsicmp( cur->family_name, cand ))
                {
                    if (!pua_cp || font_collection_has_char( cur->collection, cur->family_name, pua_cp ))
                    {
                        lstrcpynW( out_fam, cur->family_name, out_cch );
                        *out_col = cur->collection;
                        IDWriteFontCollection_AddRef( *out_col );
                        if (out_has_pua_glyph) *out_has_pua_glyph = TRUE;
                        unlock_render();
                        if (sys_col) IDWriteFontCollection_Release( sys_col );
                        return TRUE;
                    }
                }
            }
        }
        unlock_render();
    }

    /* Case 4: Icon font / PUA glyph fallback -> search ALL bundled fonts for one that actually has the glyph */
    if (wants_icon_font || has_pua)
    {
        struct xaml_custom_font_entry *best = NULL, *cur;
        BOOL matched_glyph = FALSE;
        lock_render();
        if (pua_cp)
        {
            /* Pass 4a: prefer a bundled font that genuinely contains pua_cp */
            LIST_FOR_EACH_ENTRY( cur, &g_custom_fonts, struct xaml_custom_font_entry, entry )
            {
                if (cur->collection && font_collection_has_char( cur->collection, cur->family_name, pua_cp ))
                {
                    best = cur;
                    matched_glyph = TRUE;
                    if (cur->is_mdl2_fallback) break;
                }
            }
        }
        if (!best)
        {
            /* Pass 4b: fallback to first bundled icon font when glyph not found */
            LIST_FOR_EACH_ENTRY( cur, &g_custom_fonts, struct xaml_custom_font_entry, entry )
            {
                if (cur->is_mdl2_fallback) { best = cur; break; }
                if (!best) best = cur;
            }
        }
        if (best && best->collection)
        {
            lstrcpynW( out_fam, best->family_name, out_cch );
            *out_col = best->collection;
            IDWriteFontCollection_AddRef( *out_col );
            if (out_has_pua_glyph) *out_has_pua_glyph = (!pua_cp || matched_glyph);
            unlock_render();
            if (sys_col) IDWriteFontCollection_Release( sys_col );
            return TRUE;
        }
        unlock_render();
    }

    if (sys_col) IDWriteFontCollection_Release( sys_col );
    lstrcpynW( out_fam, (font_family && *font_family) ? font_family : L"Segoe UI", out_cch );
    return FALSE;
}

static BOOL resolve_dwrite_font( IDWriteFactory *dwrite, const WCHAR *font_family, const WCHAR *text, UINT32 len,
                                 WCHAR *out_fam, DWORD out_cch, IDWriteFontCollection **out_col, BOOL *out_has_pua_glyph )
{
    const WCHAR *key_fam = (font_family && *font_family) ? font_family : L"Segoe UI";
    BOOL has_pua = text_has_pua_glyphs( text, len );
    UINT32 pua_cp = (has_pua && text && len > 0) ? (UINT32)text[0] : 0;
    UINT32 i;
    BOOL ret, has_g = !has_pua;

    if (wcslen( key_fam ) < ARRAY_SIZE( g_font_resolve_cache[0].input_fam ))
    {
        lock_render();
        for (i = 0; i < FONT_RESOLVE_CACHE_SIZE; i++)
        {
            struct xaml_font_resolve_cache_entry *ce = &g_font_resolve_cache[i];
            if (ce->valid && ce->pua_cp == pua_cp && !wcscmp( ce->input_fam, key_fam ))
            {
                lstrcpynW( out_fam, ce->resolved_fam, out_cch );
                *out_col = ce->col;
                if (*out_col) IDWriteFontCollection_AddRef( *out_col );
                if (out_has_pua_glyph) *out_has_pua_glyph = ce->has_pua_glyph;
                ret = ce->ret;
                unlock_render();
                return ret;
            }
        }
        unlock_render();
    }

    ret = resolve_dwrite_font_uncached( dwrite, font_family, text, len, out_fam, out_cch, out_col, &has_g );
    if (out_has_pua_glyph) *out_has_pua_glyph = has_g;

    if (wcslen( key_fam ) < ARRAY_SIZE( g_font_resolve_cache[0].input_fam ))
    {
        lock_render();
        {
            struct xaml_font_resolve_cache_entry *ce = &g_font_resolve_cache[g_font_resolve_cache_next % FONT_RESOLVE_CACHE_SIZE];
            g_font_resolve_cache_next++;
            if (ce->valid && ce->col) IDWriteFontCollection_Release( ce->col );
            lstrcpynW( ce->input_fam, key_fam, ARRAY_SIZE( ce->input_fam ) );
            ce->pua_cp = pua_cp;
            lstrcpynW( ce->resolved_fam, out_fam, ARRAY_SIZE( ce->resolved_fam ) );
            ce->col = *out_col;
            if (ce->col) IDWriteFontCollection_AddRef( ce->col );
            ce->has_pua_glyph = has_g;
            ce->ret = ret;
            ce->valid = TRUE;
        }
        unlock_render();
    }
    return ret;
}

static HRESULT create_dwrite_layout( IDWriteFactory *dwrite, const WCHAR *text, UINT32 len,
                                     const WCHAR *font_family, DOUBLE font_size, UINT16 font_weight,
                                     FontStyle font_style, TextAlignment halign,
                                     DWRITE_PARAGRAPH_ALIGNMENT valign, TextWrapping wrapping,
                                     FLOAT max_w, FLOAT max_h, IDWriteTextLayout **out_layout,
                                     BOOL *out_has_pua_glyph )
{
    IDWriteTextFormat *fmt = NULL;
    IDWriteTextLayout *layout = NULL;
    IDWriteFontCollection *custom_col = NULL;
    WCHAR resolved_fam[128];
    FLOAT sz = (font_size > 0.0 && !isnan( font_size )) ? (FLOAT)font_size : 14.0f;
    DWRITE_FONT_WEIGHT weight = (font_weight >= 100 && font_weight <= 999) ? (DWRITE_FONT_WEIGHT)font_weight : DWRITE_FONT_WEIGHT_NORMAL;
    DWRITE_FONT_STYLE dstyle = map_font_style( font_style );
    HRESULT hr;
    UINT32 i;

    if (!dwrite || !out_layout) return E_INVALIDARG;
    *out_layout = NULL;

    resolve_dwrite_font( dwrite, font_family, text, len, resolved_fam, ARRAY_SIZE( resolved_fam ),
                         &custom_col, out_has_pua_glyph );

    lock_render();
    for (i = 0; i < DWRITE_FMT_CACHE_SIZE; i++)
    {
        struct xaml_dwrite_fmt_cache_entry *fe = &g_dwrite_fmt_cache[i];
        if (fe->valid && fe->fmt && fe->col == custom_col && fe->size == sz && fe->weight == weight &&
            fe->style == dstyle && fe->halign == halign && fe->valign == valign && fe->wrapping == wrapping &&
            !wcscmp( fe->fam, resolved_fam ))
        {
            fmt = fe->fmt;
            IDWriteTextFormat_AddRef( fmt );
            break;
        }
    }
    unlock_render();

    if (!fmt)
    {
        hr = IDWriteFactory_CreateTextFormat( dwrite, resolved_fam, custom_col, weight, dstyle,
                                              DWRITE_FONT_STRETCH_NORMAL, sz, L"en-us", &fmt );
        if (FAILED(hr) || !fmt)
        {
            hr = IDWriteFactory_CreateTextFormat( dwrite, L"Arial", NULL, weight, dstyle,
                                                  DWRITE_FONT_STRETCH_NORMAL, sz, L"", &fmt );
            if (FAILED(hr) || !fmt)
            {
                if (custom_col) IDWriteFontCollection_Release( custom_col );
                return hr;
            }
        }
        IDWriteTextFormat_SetTextAlignment( fmt, map_text_alignment( halign ) );
        IDWriteTextFormat_SetParagraphAlignment( fmt, valign );
        IDWriteTextFormat_SetWordWrapping( fmt, map_word_wrapping( wrapping ) );

        lock_render();
        {
            struct xaml_dwrite_fmt_cache_entry *fe = &g_dwrite_fmt_cache[g_dwrite_fmt_cache_next % DWRITE_FMT_CACHE_SIZE];
            g_dwrite_fmt_cache_next++;
            if (fe->valid)
            {
                if (fe->fmt) IDWriteTextFormat_Release( fe->fmt );
                if (fe->col) IDWriteFontCollection_Release( fe->col );
            }
            lstrcpynW( fe->fam, resolved_fam, ARRAY_SIZE( fe->fam ) );
            fe->col = custom_col;
            if (fe->col) IDWriteFontCollection_AddRef( fe->col );
            fe->size = sz;
            fe->weight = weight;
            fe->style = dstyle;
            fe->halign = halign;
            fe->valign = valign;
            fe->wrapping = wrapping;
            fe->fmt = fmt;
            IDWriteTextFormat_AddRef( fmt );
            fe->valid = TRUE;
        }
        unlock_render();
    }
    if (custom_col) IDWriteFontCollection_Release( custom_col );

    hr = IDWriteFactory_CreateTextLayout( dwrite, text ? text : L"", len, fmt, max_w, max_h, &layout );
    IDWriteTextFormat_Release( fmt );
    if (FAILED(hr)) return hr;

    *out_layout = layout;
    return S_OK;
}

static HRESULT xaml_render_measure_text( const WCHAR *text, UINT32 len, const WCHAR *font_family,
                                         DOUBLE font_size, UINT16 font_weight, FontStyle font_style,
                                         DOUBLE max_width, TextWrapping wrapping, Size *out_size )
{
    IDWriteFactory *dwrite;
    FLOAT sz = (font_size > 0.0 && !isnan( font_size )) ? (FLOAT)font_size : 14.0f;
    FLOAT mw;
    TextWrapping eff_wrap = wrapping;
    HDC hdc;

    if (!out_size) return E_POINTER;
    out_size->Width = 0.0f;
    out_size->Height = sz * 1.35f;

    if (!text) text = L"";
    if (len == 0)
    {
        out_size->Width = 0.0f;
        out_size->Height = sz * 1.35f;
        return S_OK;
    }

    if (isnan( max_width ) || isinf( max_width ) || max_width <= 0.0 || max_width > 1e6)
    {
        mw = 1e6f;
        eff_wrap = TextWrapping_NoWrap;
    }
    else
    {
        mw = (FLOAT)max_width;
    }

    /* 0. Measure cache lookup (for short/medium strings) */
    {
        const WCHAR *fam_k = (font_family && *font_family) ? font_family : L"Segoe UI";
        size_t flen = wcslen( fam_k );
        if (len < ARRAY_SIZE( g_measure_text_cache[0].text ) && flen < ARRAY_SIZE( g_measure_text_cache[0].fam ))
        {
            UINT32 h = 2166136261u;
            UINT32 sz_bits, mw_bits;
            memcpy( &sz_bits, &sz, sizeof(sz_bits) );
            memcpy( &mw_bits, &mw, sizeof(mw_bits) );
            h = render_fnv1a_wstr( h, text, len );
            h = render_fnv1a_wstr( h, fam_k, (UINT32)flen );
            h ^= sz_bits ^ ((UINT32)font_weight << 16) ^ ((UINT32)font_style << 8) ^ (UINT32)eff_wrap ^ mw_bits;
            h *= 16777619u;
            lock_render();
            {
                struct xaml_measure_text_cache_entry *me = &g_measure_text_cache[h & (MEASURE_TEXT_CACHE_SIZE - 1)];
                if (me->valid && me->hash == h && me->text_len == len && me->size == sz &&
                    me->weight == font_weight && me->style == font_style && me->mw == mw && me->wrap == eff_wrap &&
                    !wmemcmp( me->text, text, len ) && !wcscmp( me->fam, fam_k ))
                {
                    *out_size = me->result;
                    unlock_render();
                    return S_OK;
                }
            }
            unlock_render();
        }
    }

    /* 1. DirectWrite measurement */
    dwrite = ensure_dwrite_factory();
    if (dwrite)
    {
        IDWriteTextLayout *layout = NULL;
        if (SUCCEEDED(create_dwrite_layout( dwrite, text, len, font_family, sz, font_weight, font_style,
                                            TextAlignment_Left, DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
                                            eff_wrap, mw, 1e6f, &layout, NULL )) && layout)
        {
            DWRITE_TEXT_METRICS metrics;
            memset( &metrics, 0, sizeof(metrics) );
            if (SUCCEEDED(IDWriteTextLayout_GetMetrics( layout, &metrics )))
            {
                const WCHAR *fam_k = (font_family && *font_family) ? font_family : L"Segoe UI";
                size_t flen = wcslen( fam_k );
                out_size->Width = ceilf( metrics.widthIncludingTrailingWhitespace );
                out_size->Height = ceilf( metrics.height );
                IDWriteTextLayout_Release( layout );
                if (len < ARRAY_SIZE( g_measure_text_cache[0].text ) && flen < ARRAY_SIZE( g_measure_text_cache[0].fam ))
                {
                    UINT32 h = 2166136261u;
                    UINT32 sz_bits, mw_bits;
                    memcpy( &sz_bits, &sz, sizeof(sz_bits) );
                    memcpy( &mw_bits, &mw, sizeof(mw_bits) );
                    h = render_fnv1a_wstr( h, text, len );
                    h = render_fnv1a_wstr( h, fam_k, (UINT32)flen );
                    h ^= sz_bits ^ ((UINT32)font_weight << 16) ^ ((UINT32)font_style << 8) ^ (UINT32)eff_wrap ^ mw_bits;
                    h *= 16777619u;
                    lock_render();
                    {
                        struct xaml_measure_text_cache_entry *me = &g_measure_text_cache[h & (MEASURE_TEXT_CACHE_SIZE - 1)];
                        me->hash = h;
                        me->text_len = len;
                        memcpy( me->text, text, len * sizeof(WCHAR) );
                        me->text[len] = 0;
                        lstrcpynW( me->fam, fam_k, ARRAY_SIZE( me->fam ) );
                        me->size = sz;
                        me->weight = font_weight;
                        me->style = font_style;
                        me->mw = mw;
                        me->wrap = eff_wrap;
                        me->result = *out_size;
                        me->valid = TRUE;
                    }
                    unlock_render();
                }
                return S_OK;
            }
            IDWriteTextLayout_Release( layout );
        }
    }

    /* 2. GDI fallback when DirectWrite is unavailable */
    hdc = GetDC( NULL );
    if (hdc)
    {
        LOGFONTW lf;
        HFONT hfont, old_font = NULL;
        RECT rc;
        UINT flags = DT_CALCRECT | DT_NOPREFIX;

        memset( &lf, 0, sizeof(lf) );
        lf.lfHeight = -(LONG)(sz + 0.5f);
        lf.lfWeight = (font_weight >= 100 && font_weight <= 999) ? font_weight : FW_NORMAL;
        lf.lfItalic = (font_style != FontStyle_Normal) ? TRUE : FALSE;
        lf.lfCharSet = DEFAULT_CHARSET;
        lstrcpynW( lf.lfFaceName, (font_family && *font_family) ? font_family : L"Segoe UI", LF_FACESIZE );

        hfont = CreateFontIndirectW( &lf );
        if (hfont) old_font = SelectObject( hdc, hfont );

        rc.left = 0;
        rc.top = 0;
        rc.right = (eff_wrap != TextWrapping_NoWrap && mw < 1e5f) ? (LONG)mw : 0;
        rc.bottom = 0;
        if (eff_wrap != TextWrapping_NoWrap && mw < 1e5f) flags |= DT_WORDBREAK;
        else flags |= DT_SINGLELINE;

        if (DrawTextW( hdc, text, (int)len, &rc, flags ) > 0)
        {
            out_size->Width = (FLOAT)(rc.right - rc.left);
            out_size->Height = (FLOAT)(rc.bottom - rc.top);
            if (old_font) SelectObject( hdc, old_font );
            if (hfont) DeleteObject( hfont );
            ReleaseDC( NULL, hdc );
            return S_OK;
        }

        if (old_font) SelectObject( hdc, old_font );
        if (hfont) DeleteObject( hfont );
        ReleaseDC( NULL, hdc );
    }

    /* 3. Pure headless metric fallback */
    out_size->Width = (FLOAT)len * sz * 0.55f;
    out_size->Height = sz * 1.35f;
    if (eff_wrap != TextWrapping_NoWrap && mw < 1e5f && out_size->Width > mw)
    {
        UINT32 lines = (UINT32)ceilf( out_size->Width / mw );
        if (lines < 1) lines = 1;
        out_size->Width = mw;
        out_size->Height = (FLOAT)lines * sz * 1.35f;
    }
    return S_OK;
}

/* ============================================================================
 * WIC Image Decoding & Per-Window ID2D1Bitmap Cache
 * ============================================================================ */
static int hex_nibble( WCHAR c )
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

static void append_unescaped_path( const WCHAR *src, WCHAR *dst, DWORD *pos, DWORD max_cch )
{
    while (*src && *pos + 1 < max_cch)
    {
        if (*src == '?' || *src == '#') break;
        if (*src == '%' && src[1] && src[2])
        {
            int hi = hex_nibble( src[1] ), lo = hex_nibble( src[2] );
            if (hi >= 0 && lo >= 0)
            {
                WCHAR ch = (WCHAR)((hi << 4) | lo);
                dst[(*pos)++] = (ch == '/') ? '\\' : ch;
                src += 3;
                continue;
            }
        }
        dst[(*pos)++] = (*src == '/') ? '\\' : *src;
        src++;
    }
    dst[*pos] = 0;
}

static BOOL try_mrt_qualified_path( WCHAR *path, DWORD cap )
{
    static const WCHAR * const qualifiers[] =
    {
        L".scale-200", L".scale-150", L".scale-125", L".scale-100",
        L".theme-dark.scale-200", L".theme-light.scale-200",
        L".theme-dark.scale-100", L".theme-light.scale-100",
        L".theme-dark", L".theme-light",
        L".targetsize-48", L".targetsize-32", L".targetsize-24", L".targetsize-16",
    };
    const WCHAR *dot, *slash;
    WCHAR stem[MAX_PATH * 2], ext[64], candidate[MAX_PATH * 2];
    size_t slen, i;
    WIN32_FIND_DATAW fd;
    HANDLE hf;

    if (GetFileAttributesW( path ) != INVALID_FILE_ATTRIBUTES)
        return TRUE;

    slash = wcsrchr( path, '\\' );
    dot = wcsrchr( path, '.' );
    if (!dot || (slash && dot < slash)) return FALSE;
    slen = (size_t)(dot - path);
    if (slen >= ARRAY_SIZE( stem ) || wcslen( dot ) >= ARRAY_SIZE( ext )) return FALSE;

    memcpy( stem, path, slen * sizeof(WCHAR) );
    stem[slen] = 0;
    lstrcpynW( ext, dot, ARRAY_SIZE( ext ) );

    for (i = 0; i < ARRAY_SIZE( qualifiers ); i++)
    {
        swprintf( candidate, ARRAY_SIZE( candidate ), L"%ls%ls%ls", stem, qualifiers[i], ext );
        if (GetFileAttributesW( candidate ) != INVALID_FILE_ATTRIBUTES)
        {
            lstrcpynW( path, candidate, cap );
            return TRUE;
        }
    }

    /* Wildcard scan: <stem>.*<ext> (skipping contrast-black / contrast-white) */
    swprintf( candidate, ARRAY_SIZE( candidate ), L"%ls.*%ls", stem, ext );
    hf = FindFirstFileW( candidate, &fd );
    if (hf != INVALID_HANDLE_VALUE)
    {
        BOOL found = FALSE;
        do
        {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                !wcsstr( fd.cFileName, L"contrast-black" ) &&
                !wcsstr( fd.cFileName, L"contrast-white" ))
            {
                if (slash)
                {
                    size_t dlen = (size_t)(slash - path) + 1;
                    if (dlen + wcslen( fd.cFileName ) < cap)
                    {
                        memcpy( path, path, dlen * sizeof(WCHAR) );
                        lstrcpynW( path + dlen, fd.cFileName, cap - (DWORD)dlen );
                        found = TRUE;
                        break;
                    }
                }
            }
        } while (FindNextFileW( hf, &fd ));
        FindClose( hf );
        if (found) return TRUE;
    }
    return FALSE;
}

static BOOL resolve_appdata_root( const WCHAR *bucket, WCHAR *out_root, DWORD cap )
{
    WCHAR local_app[MAX_PATH], pfn[256];
    UINT32 pfn_len = ARRAY_SIZE( pfn );
    const WCHAR *sub = NULL;
    HMODULE kbase;

    if (!_wcsicmp( bucket, L"local" )) sub = L"LocalState";
    else if (!_wcsicmp( bucket, L"localcache" )) sub = L"LocalCache";
    else if (!_wcsicmp( bucket, L"roaming" )) sub = L"RoamingState";
    else if (!_wcsicmp( bucket, L"temp" )) sub = L"TempState";
    else return FALSE;

    if (!GetEnvironmentVariableW( L"LOCALAPPDATA", local_app, ARRAY_SIZE( local_app ) ))
        return FALSE;

    pfn[0] = 0;
    kbase = GetModuleHandleW( L"kernelbase.dll" );
    if (kbase)
    {
        typedef LONG (WINAPI *pfn_GetCurrentPackageFamilyName)( UINT32 *, PWSTR );
        pfn_GetCurrentPackageFamilyName fn = (pfn_GetCurrentPackageFamilyName)GetProcAddress( kbase, "GetCurrentPackageFamilyName" );
        if (fn && fn( &pfn_len, pfn ) != ERROR_SUCCESS) pfn[0] = 0;
    }
    if (!pfn[0]) return FALSE;

    swprintf( out_root, cap, L"%ls\\Packages\\%ls\\%ls\\", local_app, pfn, sub );
    return TRUE;
}

BOOL xaml_render_resolve_uri_to_path( const WCHAR *uri, WCHAR *out_path, DWORD out_cch )
{
    WCHAR exe_dir[MAX_PATH];
    WCHAR *slash;
    const WCHAR *rel;
    DWORD i, dst = 0;

    if (!uri || !*uri || !out_path || out_cch < 4) return FALSE;

    if (!_wcsnicmp( uri, L"file:///", 8 ))
    {
        append_unescaped_path( uri + 8, out_path, &dst, out_cch );
        if (dst > 0) try_mrt_qualified_path( out_path, out_cch );
        return dst > 0;
    }

    if (!_wcsnicmp( uri, L"ms-appdata://", 13 ))
    {
        WCHAR bucket[64], root[MAX_PATH * 2];
        UINT32 blen = 0;
        rel = uri + 13;
        /* Skip optional authority up to '/' */
        while (*rel && *rel != '/') rel++;
        while (*rel == '/') rel++;
        while (*rel && *rel != '/' && blen + 1 < ARRAY_SIZE( bucket ))
            bucket[blen++] = *rel++;
        bucket[blen] = 0;
        while (*rel == '/') rel++;

        if (resolve_appdata_root( bucket, root, ARRAY_SIZE( root ) ))
        {
            for (i = 0; root[i] && dst + 1 < out_cch; i++)
                out_path[dst++] = root[i];
            append_unescaped_path( rel, out_path, &dst, out_cch );
            if (dst > 0) try_mrt_qualified_path( out_path, out_cch );
            return dst > 0;
        }
        return FALSE;
    }

    if (!_wcsnicmp( uri, L"ms-appx://", 10 ))
    {
        WCHAR host[256];
        UINT32 hlen = 0;
        rel = uri + 10;
        while (*rel && *rel != '/' && hlen + 1 < ARRAY_SIZE( host ))
            host[hlen++] = *rel++;
        host[hlen] = 0;
        while (*rel == '/') rel++;

        if (!GetModuleFileNameW( NULL, exe_dir, ARRAY_SIZE( exe_dir ) ))
            return FALSE;
        slash = wcsrchr( exe_dir, '\\' );
        if (slash) slash[1] = 0;
        else exe_dir[0] = 0;

        for (i = 0; exe_dir[i] && dst + 1 < out_cch; i++)
            out_path[dst++] = exe_dir[i];
        append_unescaped_path( rel, out_path, &dst, out_cch );
        if (dst > 0 && try_mrt_qualified_path( out_path, out_cch ))
            return TRUE;

        /* If host specified (e.g. framework package), also check sibling WindowsApps\<host>* */
        if (host[0])
        {
            WCHAR parent_dir[MAX_PATH], pat[MAX_PATH * 2];
            WCHAR *p;
            WIN32_FIND_DATAW fd;
            HANDLE hf;
            lstrcpynW( parent_dir, exe_dir, ARRAY_SIZE( parent_dir ) );
            p = wcsrchr( parent_dir, '\\' );
            if (p && p > parent_dir && p[1] == 0) { *p = 0; p = wcsrchr( parent_dir, '\\' ); }
            if (p)
            {
                p[1] = 0;
                swprintf( pat, ARRAY_SIZE( pat ), L"%ls%ls*", parent_dir, host );
                hf = FindFirstFileW( pat, &fd );
                if (hf != INVALID_HANDLE_VALUE)
                {
                    do
                    {
                        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                        {
                            WCHAR cand[MAX_PATH * 2];
                            DWORD cdst = 0;
                            swprintf( cand, ARRAY_SIZE( cand ), L"%ls%ls\\", parent_dir, fd.cFileName );
                            cdst = (DWORD)wcslen( cand );
                            append_unescaped_path( rel, cand, &cdst, ARRAY_SIZE( cand ) );
                            if (try_mrt_qualified_path( cand, ARRAY_SIZE( cand ) ))
                            {
                                lstrcpynW( out_path, cand, out_cch );
                                FindClose( hf );
                                return TRUE;
                            }
                        }
                    } while (FindNextFileW( hf, &fd ));
                    FindClose( hf );
                }
            }
        }
        return dst > 0;
    }

    /* Leading '/' in XAML paths (e.g. /WinStore.Resources/Fonts/StoreIcons.ttf) is package-relative */
    if (uri[0] == '/' && uri[1] != '/')
    {
        if (GetModuleFileNameW( NULL, exe_dir, ARRAY_SIZE( exe_dir ) ))
        {
            slash = wcsrchr( exe_dir, '\\' );
            if (slash) slash[1] = 0;
            else exe_dir[0] = 0;
            for (i = 0; exe_dir[i] && dst + 1 < out_cch; i++)
                out_path[dst++] = exe_dir[i];
            append_unescaped_path( uri + 1, out_path, &dst, out_cch );
            if (dst > 0 && try_mrt_qualified_path( out_path, out_cch ))
                return TRUE;
            dst = 0;
        }
    }

    /* Treat as local filesystem path (absolute) */
    if ((uri[0] && uri[1] == ':') || uri[0] == '\\' || uri[0] == '/')
    {
        append_unescaped_path( uri, out_path, &dst, out_cch );
        if (dst > 0) try_mrt_qualified_path( out_path, out_cch );
        return dst > 0;
    }

    if (GetModuleFileNameW( NULL, exe_dir, ARRAY_SIZE( exe_dir ) ))
    {
        slash = wcsrchr( exe_dir, '\\' );
        if (slash) slash[1] = 0;
        else exe_dir[0] = 0;
        for (i = 0; exe_dir[i] && dst + 1 < out_cch; i++)
            out_path[dst++] = exe_dir[i];
    }
    append_unescaped_path( uri, out_path, &dst, out_cch );
    if (dst > 0) try_mrt_qualified_path( out_path, out_cch );
    return dst > 0;
}

static BOOL get_or_upload_source_bitmap( struct xaml_window_render_state *state, ID2D1HwndRenderTarget *rt,
                                         IImageSource *src, ID2D1Bitmap **out_bmp, UINT32 *out_w, UINT32 *out_h )
{
    const BYTE *pixels = NULL;
    UINT32 pw = 0, ph = 0, gen = 0;
    struct xaml_mem_bitmap_entry *me, *found = NULL;

    if (!state || !rt || !src || !out_bmp || !out_w || !out_h) return FALSE;
    *out_bmp = NULL;
    *out_w = 0;
    *out_h = 0;

    xaml_image_source_ensure_loaded( src );

    if (xaml_image_source_get_pixels( src, &pixels, &pw, &ph, &gen ) && pixels && pw > 0 && ph > 0)
    {
        LIST_FOR_EACH_ENTRY( me, &state->mem_bitmap_cache, struct xaml_mem_bitmap_entry, entry )
        {
            if (me->source_key == (void *)src)
            {
                found = me;
                break;
            }
        }
        if (found && found->generation == gen && found->bitmap)
        {
            *out_bmp = found->bitmap;
            *out_w = found->pixel_width;
            *out_h = found->pixel_height;
            return TRUE;
        }
        {
            D2D1_BITMAP_PROPERTIES bp;
            D2D1_SIZE_U sz = { pw, ph };
            ID2D1Bitmap *bmp = NULL;
            bp.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
            bp.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
            bp.dpiX = 96.0f;
            bp.dpiY = 96.0f;
            if (SUCCEEDED(ID2D1HwndRenderTarget_CreateBitmap( rt, sz, pixels, pw * 4, &bp, &bmp )) && bmp)
            {
                if (!found)
                {
                    found = calloc( 1, sizeof(*found) );
                    if (found)
                    {
                        found->source_key = (void *)src;
                        list_add_tail( &state->mem_bitmap_cache, &found->entry );
                    }
                }
                if (found)
                {
                    if (found->bitmap) ID2D1Bitmap_Release( found->bitmap );
                    found->bitmap = bmp;
                    found->generation = gen;
                    found->pixel_width = pw;
                    found->pixel_height = ph;
                    *out_bmp = bmp;
                    *out_w = pw;
                    *out_h = ph;
                    return TRUE;
                }
                ID2D1Bitmap_Release( bmp );
            }
        }
        return FALSE;
    }

    /* Fallback for external/custom IBitmapImage implementations */
    {
        IBitmapImage *bi = NULL;
        if (SUCCEEDED(IImageSource_QueryInterface( src, &IID_IBitmapImage, (void **)&bi )) && bi)
        {
            IUriRuntimeClass *uri = NULL;
            if (SUCCEEDED(IBitmapImage_get_UriSource( bi, &uri )) && uri)
            {
                HSTRING uri_hs = NULL;
                if (FAILED(IUriRuntimeClass_get_AbsoluteUri( uri, &uri_hs )) || !uri_hs)
                    IUriRuntimeClass_get_RawUri( uri, &uri_hs );
                if (uri_hs)
                {
                    struct xaml_bitmap_cache_entry *entry = load_cached_bitmap( state, rt, WindowsGetStringRawBuffer( uri_hs, NULL ) );
                    WindowsDeleteString( uri_hs );
                    if (entry && !entry->load_failed && entry->bitmap && entry->pixel_width && entry->pixel_height)
                    {
                        *out_bmp = entry->bitmap;
                        *out_w = entry->pixel_width;
                        *out_h = entry->pixel_height;
                        IUriRuntimeClass_Release( uri );
                        IBitmapImage_Release( bi );
                        return TRUE;
                    }
                }
                IUriRuntimeClass_Release( uri );
            }
            IBitmapImage_Release( bi );
        }
    }
    return FALSE;
}

static BOOL get_or_upload_loaded_surface( struct xaml_window_render_state *state, ID2D1HwndRenderTarget *rt,
                                          ILoadedImageSurface *surf, ID2D1Bitmap **out_bmp, UINT32 *out_w, UINT32 *out_h )
{
    const BYTE *pixels = NULL;
    UINT32 pw = 0, ph = 0, gen = 0;

    if (!state || !rt || !surf || !out_bmp || !out_w || !out_h) return FALSE;
    *out_bmp = NULL;
    *out_w = 0;
    *out_h = 0;

    if (!xaml_loaded_surface_get_pixels( surf, &pixels, &pw, &ph ) || !pixels || !pw || !ph)
        return FALSE;

    gen = ((pw & 0xffff) << 16) ^ (ph & 0xffff) ^ (UINT32)(UINT_PTR)pixels;
    {
        struct xaml_mem_bitmap_entry *me, *found = NULL;
        D2D1_BITMAP_PROPERTIES bp;
        D2D1_SIZE_U sz = { pw, ph };
        ID2D1Bitmap *bmp = NULL;

        LIST_FOR_EACH_ENTRY( me, &state->mem_bitmap_cache, struct xaml_mem_bitmap_entry, entry )
        {
            if (me->source_key == (void *)surf)
            {
                found = me;
                break;
            }
        }
        if (found && found->generation == gen && found->bitmap)
        {
            *out_bmp = found->bitmap;
            *out_w = found->pixel_width;
            *out_h = found->pixel_height;
            return TRUE;
        }
        bp.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
        bp.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
        bp.dpiX = 96.0f;
        bp.dpiY = 96.0f;
        if (SUCCEEDED(ID2D1HwndRenderTarget_CreateBitmap( rt, sz, pixels, pw * 4, &bp, &bmp )) && bmp)
        {
            if (!found)
            {
                found = calloc( 1, sizeof(*found) );
                if (found)
                {
                    found->source_key = (void *)surf;
                    list_add_tail( &state->mem_bitmap_cache, &found->entry );
                }
            }
            if (found)
            {
                if (found->bitmap) ID2D1Bitmap_Release( found->bitmap );
                found->bitmap = bmp;
                found->generation = gen;
                found->pixel_width = pw;
                found->pixel_height = ph;
                *out_bmp = bmp;
                *out_w = pw;
                *out_h = ph;
                return TRUE;
            }
            ID2D1Bitmap_Release( bmp );
        }
    }
    return FALSE;
}

static BOOL resolve_image_uri_to_path( const WCHAR *uri, WCHAR *out_path, DWORD out_cch )
{
    return xaml_render_resolve_uri_to_path( uri, out_path, out_cch );
}

static struct xaml_bitmap_cache_entry *load_cached_bitmap( struct xaml_window_render_state *state,
                                                          ID2D1HwndRenderTarget *rt, const WCHAR *uri )
{
    struct xaml_bitmap_cache_entry *e;
    IWICImagingFactory *wic;
    WCHAR path[MAX_PATH * 2];
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICFormatConverter *conv = NULL;
    HRESULT hr;

    if (!state || !rt || !uri || !*uri) return NULL;

    LIST_FOR_EACH_ENTRY( e, &state->bitmap_cache, struct xaml_bitmap_cache_entry, entry )
    {
        if (!wcscmp( e->uri, uri ))
            return e;
    }

    /* Handle HTTP/HTTPS URIs asynchronously via WinHTTP + WIC */
    if (!_wcsnicmp( uri, L"http://", 7 ) || !_wcsnicmp( uri, L"https://", 8 ))
    {
        struct xaml_http_image_entry *he = NULL, *cur;
        BOOL need_spawn = FALSE;
        BYTE *ready_pixels = NULL;
        UINT32 rw = 0, rh = 0;
        BOOL is_failed = FALSE;

        lock_render();
        LIST_FOR_EACH_ENTRY( cur, &g_http_images, struct xaml_http_image_entry, entry )
        {
            if (!wcscmp( cur->uri, uri )) { he = cur; break; }
        }
        if (!he)
        {
            he = calloc( 1, sizeof(*he) );
            if (he)
            {
                he->uri = wcsdup( uri );
                if (he->uri) { list_add_tail( &g_http_images, &he->entry ); need_spawn = TRUE; }
                else { free( he ); he = NULL; }
            }
        }
        else if (he->done)
        {
            if (!he->failed && he->pixels && he->width && he->height)
            {
                ready_pixels = he->pixels;
                rw = he->width;
                rh = he->height;
            }
            else
            {
                is_failed = TRUE;
            }
        }
        unlock_render();

        if (need_spawn)
        {
            struct xaml_http_dl_task *task = calloc( 1, sizeof(*task) );
            if (task)
            {
                HANDLE thr;
                task->uri = wcsdup( uri );
                task->hwnd = state->hwnd;
                thr = CreateThread( NULL, 0, xaml_http_image_download_thread, task, 0, NULL );
                if (thr) CloseHandle( thr );
                else { free( task->uri ); free( task ); }
            }
            return NULL;
        }
        if (ready_pixels)
        {
            D2D1_BITMAP_PROPERTIES bp;
            D2D1_SIZE_U sz = { rw, rh };
            e = calloc( 1, sizeof(*e) );
            if (!e) return NULL;
            e->uri = wcsdup( uri );
            if (!e->uri) { free( e ); return NULL; }
            e->load_failed = TRUE;
            bp.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
            bp.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
            bp.dpiX = 96.0f;
            bp.dpiY = 96.0f;
            if (SUCCEEDED(ID2D1HwndRenderTarget_CreateBitmap( rt, sz, ready_pixels, rw * 4, &bp, &e->bitmap )) && e->bitmap)
            {
                e->pixel_width = rw;
                e->pixel_height = rh;
                e->load_failed = FALSE;
            }
            list_add_tail( &state->bitmap_cache, &e->entry );
            return e;
        }
        if (is_failed)
        {
            e = calloc( 1, sizeof(*e) );
            if (!e) return NULL;
            e->uri = wcsdup( uri );
            e->load_failed = TRUE;
            list_add_tail( &state->bitmap_cache, &e->entry );
            return e;
        }
        return NULL;
    }

    e = calloc( 1, sizeof(*e) );
    if (!e) return NULL;
    e->uri = wcsdup( uri );
    if (!e->uri) { free( e ); return NULL; }
    e->load_failed = TRUE;
    list_add_tail( &state->bitmap_cache, &e->entry );

    wic = ensure_wic_factory();
    if (!wic) return e;
    if (!resolve_image_uri_to_path( uri, path, ARRAY_SIZE( path ) )) return e;

    hr = IWICImagingFactory_CreateDecoderFromFilename(
        wic, path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder );
    if (FAILED(hr) || !decoder) return e;

    hr = IWICBitmapDecoder_GetFrame( decoder, 0, &frame );
    if (SUCCEEDED(hr) && frame)
    {
        hr = IWICImagingFactory_CreateFormatConverter( wic, &conv );
        if (SUCCEEDED(hr) && conv)
        {
            hr = IWICFormatConverter_Initialize(
                conv, (IWICBitmapSource *)frame, &local_GUID_WICPixelFormat32bppPBGRA,
                WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom );
            if (SUCCEEDED(hr))
            {
                IWICFormatConverter_GetSize( conv, &e->pixel_width, &e->pixel_height );
                hr = ID2D1HwndRenderTarget_CreateBitmapFromWicBitmap(
                    rt, (IWICBitmapSource *)conv, NULL, &e->bitmap );
                if (SUCCEEDED(hr) && e->bitmap)
                    e->load_failed = FALSE;
            }
            IWICFormatConverter_Release( conv );
        }
        IWICBitmapFrameDecode_Release( frame );
    }
    IWICBitmapDecoder_Release( decoder );
    return e;
}

/* ============================================================================
 * Element Rendering Helpers (Strictly via Public WinRT Interfaces & Hooks)
 * ============================================================================ */
static void draw_box_border( ID2D1HwndRenderTarget *rt, D2D1_RECT_F rc, Thickness bt,
                             CornerRadius cr, ID2D1Brush *border_brush )
{
    FLOAT avg_r = (FLOAT)((cr.TopLeft + cr.TopRight + cr.BottomRight + cr.BottomLeft) * 0.25);
    BOOL uniform_t = (fabs( bt.Left - bt.Top ) < 0.01 && fabs( bt.Left - bt.Right ) < 0.01 &&
                      fabs( bt.Left - bt.Bottom ) < 0.01);

    if (!rt || !border_brush) return;
    if (bt.Left <= 0.0 && bt.Top <= 0.0 && bt.Right <= 0.0 && bt.Bottom <= 0.0) return;

    if (avg_r > 0.5f)
    {
        FLOAT stroke_w = (FLOAT)((bt.Left + bt.Top + bt.Right + bt.Bottom) * 0.25);
        if (stroke_w > 0.0f)
        {
            D2D1_ROUNDED_RECT rr;
            FLOAT half = stroke_w * 0.5f;
            rr.rect.left   = rc.left + half;
            rr.rect.top    = rc.top + half;
            rr.rect.right  = rc.right - half;
            rr.rect.bottom = rc.bottom - half;
            rr.radiusX = avg_r;
            rr.radiusY = avg_r;
            if (rr.rect.right > rr.rect.left && rr.rect.bottom > rr.rect.top)
                ID2D1HwndRenderTarget_DrawRoundedRectangle( rt, &rr, border_brush, stroke_w, NULL );
        }
        return;
    }

    if (uniform_t && bt.Left > 0.0)
    {
        FLOAT stroke_w = (FLOAT)bt.Left;
        FLOAT half = stroke_w * 0.5f;
        D2D1_RECT_F stroke_rc;
        stroke_rc.left   = rc.left + half;
        stroke_rc.top    = rc.top + half;
        stroke_rc.right  = rc.right - half;
        stroke_rc.bottom = rc.bottom - half;
        if (stroke_rc.right > stroke_rc.left && stroke_rc.bottom > stroke_rc.top)
            ID2D1HwndRenderTarget_DrawRectangle( rt, &stroke_rc, border_brush, stroke_w, NULL );
        return;
    }

    /* Non-uniform border thickness: fill each edge rect individually */
    if (bt.Top > 0.0)
    {
        D2D1_RECT_F edge = { rc.left, rc.top, rc.right, rc.top + (FLOAT)bt.Top };
        ID2D1HwndRenderTarget_FillRectangle( rt, &edge, border_brush );
    }
    if (bt.Bottom > 0.0)
    {
        D2D1_RECT_F edge = { rc.left, rc.bottom - (FLOAT)bt.Bottom, rc.right, rc.bottom };
        ID2D1HwndRenderTarget_FillRectangle( rt, &edge, border_brush );
    }
    if (bt.Left > 0.0)
    {
        D2D1_RECT_F edge = { rc.left, rc.top, rc.left + (FLOAT)bt.Left, rc.bottom };
        ID2D1HwndRenderTarget_FillRectangle( rt, &edge, border_brush );
    }
    if (bt.Right > 0.0)
    {
        D2D1_RECT_F edge = { rc.right - (FLOAT)bt.Right, rc.top, rc.right, rc.bottom };
        ID2D1HwndRenderTarget_FillRectangle( rt, &edge, border_brush );
    }
}

static BOOL draw_fallback_pua_glyph( ID2D1HwndRenderTarget *rt, WCHAR ch, D2D1_RECT_F rect,
                                     DOUBLE font_size, ID2D1Brush *brush )
{
    FLOAT cx = (rect.left + rect.right) * 0.5f;
    FLOAT cy = (rect.top + rect.bottom) * 0.5f;
    FLOAT rw = rect.right - rect.left;
    FLOAT rh = rect.bottom - rect.top;
    FLOAT sz = (font_size > 4.0 && !isnan( font_size )) ? (FLOAT)font_size : 16.0f;
    FLOAT r, sw;
    D2D1_POINT_2F p1, p2, p3;

    if (rw > 0.0f && sz > rw * 0.85f) sz = rw * 0.85f;
    if (rh > 0.0f && sz > rh * 0.85f) sz = rh * 0.85f;
    if (sz < 6.0f) sz = 6.0f;
    r = sz * 0.35f;
    sw = sz >= 18.0f ? 1.75f : 1.35f;

    switch (ch)
    {
    case 0xE76B: case 0xE973: case 0xE00E: case 0xE0E2: case 0xEDD9: /* ChevronLeft / ChevronLeftSmall */
        p1.x = cx + r * 0.45f; p1.y = cy - r;
        p2.x = cx - r * 0.45f; p2.y = cy;
        p3.x = cx + r * 0.45f; p3.y = cy + r;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        ID2D1HwndRenderTarget_DrawLine( rt, p2, p3, brush, sw, NULL );
        return TRUE;

    case 0xE76C: case 0xE974: case 0xE00F: case 0xE0E3: case 0xEDDA: /* ChevronRight / ChevronRightSmall */
        p1.x = cx - r * 0.45f; p1.y = cy - r;
        p2.x = cx + r * 0.45f; p2.y = cy;
        p3.x = cx - r * 0.45f; p3.y = cy + r;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        ID2D1HwndRenderTarget_DrawLine( rt, p2, p3, brush, sw, NULL );
        return TRUE;

    case 0xE70E: case 0xE972: case 0xE011: case 0xE0E5: case 0xEDDC: /* ChevronDown / ChevronDownSmall */
        p1.x = cx - r; p1.y = cy - r * 0.45f;
        p2.x = cx;     p2.y = cy + r * 0.45f;
        p3.x = cx + r; p3.y = cy - r * 0.45f;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        ID2D1HwndRenderTarget_DrawLine( rt, p2, p3, brush, sw, NULL );
        return TRUE;

    case 0xE70D: case 0xE971: case 0xE010: case 0xE0E4: case 0xEDDB: /* ChevronUp / ChevronUpSmall */
        p1.x = cx - r; p1.y = cy + r * 0.45f;
        p2.x = cx;     p2.y = cy - r * 0.45f;
        p3.x = cx + r; p3.y = cy + r * 0.45f;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        ID2D1HwndRenderTarget_DrawLine( rt, p2, p3, brush, sw, NULL );
        return TRUE;

    case 0xE72B: case 0xE0A6: /* Back arrow */
        p1.x = cx + r; p1.y = cy; p2.x = cx - r; p2.y = cy;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        p1.x = cx - r * 0.15f; p1.y = cy - r * 0.8f;
        p3.x = cx - r * 0.15f; p3.y = cy + r * 0.8f;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        ID2D1HwndRenderTarget_DrawLine( rt, p2, p3, brush, sw, NULL );
        return TRUE;

    case 0xE72A: case 0xE0AB: /* Forward arrow */
        p1.x = cx - r; p1.y = cy; p2.x = cx + r; p2.y = cy;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        p1.x = cx + r * 0.15f; p1.y = cy - r * 0.8f;
        p3.x = cx + r * 0.15f; p3.y = cy + r * 0.8f;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        ID2D1HwndRenderTarget_DrawLine( rt, p2, p3, brush, sw, NULL );
        return TRUE;

    case 0xE721: case 0xE11A: /* Search magnifying glass */
    {
        D2D1_ELLIPSE lens = { { cx - r * 0.2f, cy - r * 0.2f }, r * 0.65f, r * 0.65f };
        ID2D1HwndRenderTarget_DrawEllipse( rt, &lens, brush, sw, NULL );
        p1.x = cx + r * 0.26f; p1.y = cy + r * 0.26f;
        p2.x = cx + r * 0.95f; p2.y = cy + r * 0.95f;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        return TRUE;
    }

    case 0xE77B: case 0xE13D: case 0xE2AF: /* Contact / Profile */
    {
        D2D1_ELLIPSE head = { { cx, cy - r * 0.42f }, r * 0.42f, r * 0.42f };
        D2D1_ROUNDED_RECT body = { { cx - r * 0.85f, cy + r * 0.15f, cx + r * 0.85f, cy + r * 0.95f }, r * 0.55f, r * 0.55f };
        ID2D1HwndRenderTarget_DrawEllipse( rt, &head, brush, sw, NULL );
        ID2D1HwndRenderTarget_DrawRoundedRectangle( rt, &body, brush, sw, NULL );
        return TRUE;
    }

    case 0xE700: /* GlobalNavButton (hamburger) */
        p1.x = cx - r; p2.x = cx + r;
        p1.y = p2.y = cy - r * 0.65f; ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        p1.y = p2.y = cy;             ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        p1.y = p2.y = cy + r * 0.65f; ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        return TRUE;

    case 0xE711: case 0xE8BB: case 0xE10A: /* Cancel / Close X */
        p1.x = cx - r * 0.75f; p1.y = cy - r * 0.75f;
        p2.x = cx + r * 0.75f; p2.y = cy + r * 0.75f;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        p1.x = cx + r * 0.75f; p1.y = cy - r * 0.75f;
        p2.x = cx - r * 0.75f; p2.y = cy + r * 0.75f;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        return TRUE;

    case 0xE710: case 0xE109: /* Add + */
        p1.x = cx - r * 0.8f; p1.y = cy; p2.x = cx + r * 0.8f; p2.y = cy;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        p1.x = cx; p1.y = cy - r * 0.8f; p2.x = cx; p2.y = cy + r * 0.8f;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        return TRUE;

    case 0xE738: case 0xE108: /* Remove - */
        p1.x = cx - r * 0.8f; p1.y = cy; p2.x = cx + r * 0.8f; p2.y = cy;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        return TRUE;

    case 0xEA3B: /* CircleFill */
    {
        D2D1_ELLIPSE dot = { { cx, cy }, r * 0.65f, r * 0.65f };
        ID2D1HwndRenderTarget_FillEllipse( rt, &dot, brush );
        return TRUE;
    }

    case 0xE712: case 0xE10C: /* More (...) */
    {
        FLOAT dr = sw * 0.75f;
        D2D1_ELLIPSE d1 = { { cx - r * 0.7f, cy }, dr, dr };
        D2D1_ELLIPSE d2 = { { cx, cy }, dr, dr };
        D2D1_ELLIPSE d3 = { { cx + r * 0.7f, cy }, dr, dr };
        ID2D1HwndRenderTarget_FillEllipse( rt, &d1, brush );
        ID2D1HwndRenderTarget_FillEllipse( rt, &d2, brush );
        ID2D1HwndRenderTarget_FillEllipse( rt, &d3, brush );
        return TRUE;
    }

    case 0xE73E: case 0xE001: case 0xE10B: /* CheckMark */
        p1.x = cx - r * 0.8f; p1.y = cy;
        p2.x = cx - r * 0.2f; p2.y = cy + r * 0.65f;
        p3.x = cx + r * 0.85f; p3.y = cy - r * 0.65f;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        ID2D1HwndRenderTarget_DrawLine( rt, p2, p3, brush, sw, NULL );
        return TRUE;

    case 0xE896: case 0xE118: /* Download */
        p1.x = cx; p1.y = cy - r * 0.85f; p2.x = cx; p2.y = cy + r * 0.45f;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        p1.x = cx - r * 0.55f; p1.y = cy - r * 0.05f;
        p3.x = cx + r * 0.55f; p3.y = cy - r * 0.05f;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        ID2D1HwndRenderTarget_DrawLine( rt, p2, p3, brush, sw, NULL );
        p1.x = cx - r * 0.85f; p1.y = cy + r * 0.85f;
        p2.x = cx + r * 0.85f; p2.y = cy + r * 0.85f;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        return TRUE;

    case 0xE80F: case 0xE10F: /* Home */
        p1.x = cx - r * 0.9f; p1.y = cy - r * 0.05f;
        p2.x = cx;            p2.y = cy - r * 0.9f;
        p3.x = cx + r * 0.9f; p3.y = cy - r * 0.05f;
        ID2D1HwndRenderTarget_DrawLine( rt, p1, p2, brush, sw, NULL );
        ID2D1HwndRenderTarget_DrawLine( rt, p2, p3, brush, sw, NULL );
        {
            D2D1_RECT_F house = { cx - r * 0.65f, cy - r * 0.05f, cx + r * 0.65f, cy + r * 0.85f };
            ID2D1HwndRenderTarget_DrawRectangle( rt, &house, brush, sw, NULL );
        }
        return TRUE;

    case 0xE713: case 0xE115: /* Settings */
    {
        D2D1_ELLIPSE outer_c = { { cx, cy }, r * 0.8f, r * 0.8f };
        D2D1_ELLIPSE inner_c = { { cx, cy }, r * 0.35f, r * 0.35f };
        ID2D1HwndRenderTarget_DrawEllipse( rt, &outer_c, brush, sw, NULL );
        ID2D1HwndRenderTarget_DrawEllipse( rt, &inner_c, brush, sw, NULL );
        return TRUE;
    }

    case 0xE71D: case 0xE80A: /* AllApps / Library 2x2 grid */
    {
        FLOAT g = r * 0.15f;
        D2D1_RECT_F r1 = { cx - r * 0.8f, cy - r * 0.8f, cx - g, cy - g };
        D2D1_RECT_F r2 = { cx + g, cy - r * 0.8f, cx + r * 0.8f, cy - g };
        D2D1_RECT_F r3 = { cx - r * 0.8f, cy + g, cx - g, cy + r * 0.8f };
        D2D1_RECT_F r4 = { cx + g, cy + g, cx + r * 0.8f, cy + r * 0.8f };
        ID2D1HwndRenderTarget_DrawRectangle( rt, &r1, brush, sw, NULL );
        ID2D1HwndRenderTarget_DrawRectangle( rt, &r2, brush, sw, NULL );
        ID2D1HwndRenderTarget_DrawRectangle( rt, &r3, brush, sw, NULL );
        ID2D1HwndRenderTarget_DrawRectangle( rt, &r4, brush, sw, NULL );
        return TRUE;
    }

    case 0xE72C: case 0xE149: /* Refresh */
    {
        D2D1_ELLIPSE ring = { { cx, cy }, r * 0.75f, r * 0.75f };
        ID2D1HwndRenderTarget_DrawEllipse( rt, &ring, brush, sw, NULL );
        return TRUE;
    }

    case 0xE734: case 0xE735: case 0xE1CF: /* Star */
    {
        D2D1_ELLIPSE star = { { cx, cy }, r * 0.55f, r * 0.55f };
        if (ch == 0xE735) ID2D1HwndRenderTarget_FillEllipse( rt, &star, brush );
        else ID2D1HwndRenderTarget_DrawEllipse( rt, &star, brush, sw, NULL );
        return TRUE;
    }

    default:
        return FALSE;
    }
}

static void draw_formatted_text( struct xaml_render_context *ctx, const WCHAR *text, UINT32 len,
                                 D2D1_RECT_F rect, IBrush *fg_brush, DOUBLE font_size,
                                 IFontFamily *font_family, FontWeight font_weight, FontStyle font_style,
                                 TextAlignment halign, DWRITE_PARAGRAPH_ALIGNMENT valign,
                                 TextWrapping wrapping, FLOAT opacity_mult, BOOL draw_caret )
{
    HSTRING fam_hs = NULL;
    const WCHAR *fam_str = L"Segoe UI";
    IDWriteTextLayout *layout = NULL;
    ID2D1Brush *brush = NULL;
    BOOL has_pua_glyph = TRUE;
    FLOAT w = rect.right - rect.left;
    FLOAT h = rect.bottom - rect.top;
    D2D1_POINT_2F origin;

    if (!ctx || !ctx->rt || !ctx->dwrite) return;
    if (w <= 0.0f) w = 1.0f;
    if (h <= 0.0f) h = 1.0f;

    if (font_family)
    {
        if (SUCCEEDED(IFontFamily_get_Source( font_family, &fam_hs )) && fam_hs)
        {
            const WCHAR *s = WindowsGetStringRawBuffer( fam_hs, NULL );
            if (s && *s) fam_str = s;
        }
    }

    if (fg_brush)
    {
        brush = create_d2d_brush( ctx->state, ctx->rt, fg_brush, rect, ctx->effective_opacity * opacity_mult );
    }
    else
    {
        D2D1_COLOR_F def_fg = ctx->is_dark_theme
            ? make_d2d_color( 0.96f, 0.96f, 0.96f, ctx->effective_opacity * opacity_mult )
            : make_d2d_color( 0.10f, 0.10f, 0.10f, ctx->effective_opacity * opacity_mult );
        brush = create_solid_d2d_brush( ctx->rt, def_fg );
    }

    if (brush)
    {
        INT64 t_lay0 = ctx->perf ? xaml_perf_now_us() : 0;
        HRESULT lhr = (len > 0) ? create_dwrite_layout( ctx->dwrite, text, len, fam_str, font_size,
                                                        font_weight.Weight, font_style, halign, valign,
                                                        wrapping, w, h, &layout, &has_pua_glyph ) : E_FAIL;
        if (ctx->perf && len > 0)
        {
            ctx->perf_text_calls++;
            ctx->perf_text_layout_us += xaml_perf_now_us() - t_lay0;
        }
        if (len > 0 && SUCCEEDED(lhr) && layout)
        {
            INT64 t_draw0 = ctx->perf ? xaml_perf_now_us() : 0;
            if (!has_pua_glyph && len == 1 && text[0] >= 0xE000 && text[0] <= 0xF8FF)
            {
                if (!draw_fallback_pua_glyph( ctx->rt, text[0], rect, font_size, brush ))
                {
                    TRACE( "Unmapped PUA glyph U+%04X (font=%s)\n", (unsigned)text[0], debugstr_w( fam_str ) );
                    origin.x = rect.left;
                    origin.y = rect.top;
                    ID2D1HwndRenderTarget_DrawTextLayout( ctx->rt, origin, layout, brush, D2D1_DRAW_TEXT_OPTIONS_NONE );
                }
            }
            else
            {
                origin.x = rect.left;
                origin.y = rect.top;
                ID2D1HwndRenderTarget_DrawTextLayout( ctx->rt, origin, layout, brush, D2D1_DRAW_TEXT_OPTIONS_NONE );
            }
            if (ctx->perf)
                ctx->perf_text_draw_us += xaml_perf_now_us() - t_draw0;

            if (draw_caret)
            {
                DWRITE_TEXT_METRICS m;
                memset( &m, 0, sizeof(m) );
                if (SUCCEEDED(IDWriteTextLayout_GetMetrics( layout, &m )))
                {
                    D2D1_POINT_2F p1, p2;
                    p1.x = rect.left + m.left + m.widthIncludingTrailingWhitespace + 1.0f;
                    p1.y = rect.top + m.top;
                    p2.x = p1.x;
                    p2.y = p1.y + (m.height > 2.0f ? m.height : (FLOAT)(font_size > 0.0 ? font_size : 14.0));
                    ID2D1HwndRenderTarget_DrawLine( ctx->rt, p1, p2, brush, 1.5f, NULL );
                }
            }
            IDWriteTextLayout_Release( layout );
        }
        else if (draw_caret)
        {
            D2D1_POINT_2F p1, p2;
            FLOAT ch = (FLOAT)(font_size > 0.0 ? font_size * 1.2 : 16.0);
            p1.x = rect.left + 1.0f;
            p1.y = rect.top + 2.0f;
            p2.x = p1.x;
            p2.y = p1.y + ch;
            ID2D1HwndRenderTarget_DrawLine( ctx->rt, p1, p2, brush, 1.5f, NULL );
        }
        ID2D1Brush_Release( brush );
    }

    if (fam_hs) WindowsDeleteString( fam_hs );
}

static BOOL compute_image_brush_clip_rect( IBrush *xaml_brush, D2D1_RECT_F bounds, D2D1_RECT_F *out_clip )
{
    IImageBrush *img_brush = NULL;
    IImageSource *src = NULL;
    ITileBrush *tb = NULL;
    Stretch stretch = Stretch_Fill;
    UINT32 pw = 0, ph = 0;
    FLOAT bw = bounds.right - bounds.left;
    FLOAT bh = bounds.bottom - bounds.top;
    FLOAT sx, sy, tx, ty;
    BOOL clipped = FALSE;

    if (!xaml_brush || !out_clip || bw <= 0.0f || bh <= 0.0f) return FALSE;
    if (FAILED(IBrush_QueryInterface( xaml_brush, &IID_IImageBrush, (void **)&img_brush )) || !img_brush)
        return FALSE;

    if (SUCCEEDED(IBrush_QueryInterface( xaml_brush, &IID_ITileBrush, (void **)&tb )) && tb)
    {
        ITileBrush_get_Stretch( tb, &stretch );
        ITileBrush_Release( tb );
    }
    if ((stretch == Stretch_Uniform || stretch == Stretch_None) &&
        SUCCEEDED(IImageBrush_get_ImageSource( img_brush, &src )) && src)
    {
        if (xaml_image_source_get_dimensions( src, &pw, &ph ) && pw > 0 && ph > 0)
        {
            FLOAT iw = (FLOAT)pw, ih = (FLOAT)ph;
            if (stretch == Stretch_Uniform)
            {
                FLOAT sc = (bw / iw < bh / ih) ? (bw / iw) : (bh / ih);
                sx = sc; sy = sc;
                tx = bounds.left + (bw - iw * sc) * 0.5f;
                ty = bounds.top + (bh - ih * sc) * 0.5f;
            }
            else
            {
                sx = 1.0f; sy = 1.0f;
                tx = bounds.left;
                ty = bounds.top;
            }
            out_clip->left = tx > bounds.left ? tx : bounds.left;
            out_clip->top = ty > bounds.top ? ty : bounds.top;
            out_clip->right = (tx + iw * sx) < bounds.right ? (tx + iw * sx) : bounds.right;
            out_clip->bottom = (ty + ih * sy) < bounds.bottom ? (ty + ih * sy) : bounds.bottom;
            clipped = TRUE;
        }
        IImageSource_Release( src );
    }
    IImageBrush_Release( img_brush );
    return clipped;
}

static void fill_box_with_brush( struct xaml_render_context *ctx, D2D1_RECT_F bounds, FLOAT avg_r, IBrush *bg )
{
    ID2D1Brush *d2d_bg;
    D2D1_RECT_F clip_rc;
    BOOL pushed = FALSE;

    if (!bg) return;
    d2d_bg = create_d2d_brush( ctx->state, ctx->rt, bg, bounds, ctx->effective_opacity );
    if (!d2d_bg) return;

    if (compute_image_brush_clip_rect( bg, bounds, &clip_rc ))
    {
        if (clip_rc.right <= clip_rc.left || clip_rc.bottom <= clip_rc.top)
        {
            ID2D1Brush_Release( d2d_bg );
            return;
        }
        ID2D1HwndRenderTarget_PushAxisAlignedClip( ctx->rt, &clip_rc, D2D1_ANTIALIAS_MODE_ALIASED );
        pushed = TRUE;
    }

    if (avg_r > 0.5f)
    {
        D2D1_ROUNDED_RECT rr;
        rr.rect = bounds;
        rr.radiusX = avg_r;
        rr.radiusY = avg_r;
        ID2D1HwndRenderTarget_FillRoundedRectangle( ctx->rt, &rr, d2d_bg );
    }
    else
    {
        ID2D1HwndRenderTarget_FillRectangle( ctx->rt, &bounds, d2d_bg );
    }

    if (pushed)
        ID2D1HwndRenderTarget_PopAxisAlignedClip( ctx->rt );
    ID2D1Brush_Release( d2d_bg );
}

static void render_border( struct xaml_render_context *ctx, IBorder *border, D2D1_RECT_F bounds )
{
    IBrush *bg = NULL, *bb = NULL;
    Thickness bt;
    CornerRadius cr;
    FLOAT avg_r;

    memset( &bt, 0, sizeof(bt) );
    memset( &cr, 0, sizeof(cr) );
    IBorder_get_Background( border, &bg );
    IBorder_get_BorderBrush( border, &bb );
    IBorder_get_BorderThickness( border, &bt );
    IBorder_get_CornerRadius( border, &cr );
    avg_r = (FLOAT)((cr.TopLeft + cr.TopRight + cr.BottomRight + cr.BottomLeft) * 0.25);

    if (bg)
    {
        fill_box_with_brush( ctx, bounds, avg_r, bg );
        IBrush_Release( bg );
    }

    if (bb)
    {
        ID2D1Brush *d2d_bb = create_d2d_brush( ctx->state, ctx->rt, bb, bounds, ctx->effective_opacity );
        if (d2d_bb)
        {
            draw_box_border( ctx->rt, bounds, bt, cr, d2d_bb );
            ID2D1Brush_Release( d2d_bb );
        }
        IBrush_Release( bb );
    }
}

static void render_panel( struct xaml_render_context *ctx, struct xaml_uielement *elem,
                          IPanel *panel, D2D1_RECT_F bounds )
{
    IBrush *bg = NULL, *bb = NULL;
    Thickness bt;
    CornerRadius cr;
    FLOAT avg_r = 0.0f;

    memset( &bt, 0, sizeof(bt) );
    memset( &cr, 0, sizeof(cr) );
    xaml_panel_get_box_chrome( elem, &bb, &bt, &cr );
    avg_r = (FLOAT)((cr.TopLeft + cr.TopRight + cr.BottomRight + cr.BottomLeft) * 0.25);

    if (SUCCEEDED(IPanel_get_Background( panel, &bg )) && bg)
    {
        fill_box_with_brush( ctx, bounds, avg_r, bg );
        IBrush_Release( bg );
    }

    if (bb)
    {
        ID2D1Brush *d2d_bb = create_d2d_brush( ctx->state, ctx->rt, bb, bounds, ctx->effective_opacity );
        if (d2d_bb)
        {
            draw_box_border( ctx->rt, bounds, bt, cr, d2d_bb );
            ID2D1Brush_Release( d2d_bb );
        }
        IBrush_Release( bb );
    }
}

static void render_content_presenter_chrome( struct xaml_render_context *ctx, struct xaml_uielement *elem,
                                             D2D1_RECT_F bounds )
{
    IBrush *bg = NULL, *bb = NULL;
    Thickness bt, pad;
    CornerRadius cr;
    HorizontalAlignment ha;
    VerticalAlignment va;
    FLOAT avg_r;

    if (!xaml_content_presenter_get_box_chrome( elem, &bg, &bb, &bt, &cr, &pad, &ha, &va ))
        return;

    avg_r = (FLOAT)((cr.TopLeft + cr.TopRight + cr.BottomRight + cr.BottomLeft) * 0.25);

    if (bg)
    {
        ID2D1Brush *d2d_bg = create_d2d_brush( ctx->state, ctx->rt, bg, bounds, ctx->effective_opacity );
        if (d2d_bg)
        {
            if (avg_r > 0.5f)
            {
                D2D1_ROUNDED_RECT rr;
                rr.rect = bounds;
                rr.radiusX = avg_r;
                rr.radiusY = avg_r;
                ID2D1HwndRenderTarget_FillRoundedRectangle( ctx->rt, &rr, d2d_bg );
            }
            else
            {
                ID2D1HwndRenderTarget_FillRectangle( ctx->rt, &bounds, d2d_bg );
            }
            ID2D1Brush_Release( d2d_bg );
        }
        IBrush_Release( bg );
    }

    if (bb)
    {
        ID2D1Brush *d2d_bb = create_d2d_brush( ctx->state, ctx->rt, bb, bounds, ctx->effective_opacity );
        if (d2d_bb)
        {
            draw_box_border( ctx->rt, bounds, bt, cr, d2d_bb );
            ID2D1Brush_Release( d2d_bb );
        }
        IBrush_Release( bb );
    }
}

static void render_control_chrome( struct xaml_render_context *ctx, struct xaml_uielement *elem,
                                   IControl *ctrl, D2D1_RECT_F bounds )
{
    IBrush *bg = NULL, *bb = NULL;
    Thickness bt;
    CornerRadius cr;
    IButtonBase *btn = NULL;
    ITextBox *tb = NULL;
    BOOL is_button = FALSE, is_textbox = FALSE;
    BOOL has_bg = FALSE;
    FLOAT avg_r;

    /* When a Control has an instantiated ControlTemplate, the template itself
     * renders all Background / BorderBrush / CornerRadius chrome via TemplateBinding.
     */
    if (xaml_control_has_template_root( elem ))
        return;

    memset( &bt, 0, sizeof(bt) );
    memset( &cr, 0, sizeof(cr) );
    IControl_get_Background( ctrl, &bg );
    IControl_get_BorderBrush( ctrl, &bb );
    IControl_get_BorderThickness( ctrl, &bt );
    xaml_control_get_corner_radius( elem, &cr );
    has_bg = (bg != NULL);

    if (elem->obj.outer)
    {
        if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IButtonBase, (void **)&btn )) && btn)
        {
            is_button = TRUE;
            if (cr.TopLeft == 0.0 && cr.TopRight == 0.0 && cr.BottomLeft == 0.0 && cr.BottomRight == 0.0)
                cr.TopLeft = cr.TopRight = cr.BottomLeft = cr.BottomRight = 4.0;
            IButtonBase_Release( btn );
        }
        if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_ITextBox, (void **)&tb )) && tb)
        {
            is_textbox = TRUE;
            if (cr.TopLeft == 0.0 && cr.TopRight == 0.0 && cr.BottomLeft == 0.0 && cr.BottomRight == 0.0)
                cr.TopLeft = cr.TopRight = cr.BottomLeft = cr.BottomRight = 4.0;
            ITextBox_Release( tb );
        }
    }

    avg_r = (FLOAT)((cr.TopLeft + cr.TopRight + cr.BottomRight + cr.BottomLeft) * 0.25);

    if (bg)
    {
        ID2D1Brush *d2d_bg = create_d2d_brush( ctx->state, ctx->rt, bg, bounds, ctx->effective_opacity );
        if (d2d_bg)
        {
            if (avg_r > 0.5f)
            {
                D2D1_ROUNDED_RECT rr;
                rr.rect = bounds;
                rr.radiusX = avg_r;
                rr.radiusY = avg_r;
                ID2D1HwndRenderTarget_FillRoundedRectangle( ctx->rt, &rr, d2d_bg );
            }
            else
            {
                ID2D1HwndRenderTarget_FillRectangle( ctx->rt, &bounds, d2d_bg );
            }
            ID2D1Brush_Release( d2d_bg );
        }
        IBrush_Release( bg );
    }
    else if (is_button)
    {
        D2D1_COLOR_F def_bg = ctx->is_dark_theme
            ? make_d2d_color( 0.22f, 0.22f, 0.22f, ctx->effective_opacity )
            : make_d2d_color( 0.96f, 0.96f, 0.96f, ctx->effective_opacity );
        ID2D1Brush *d2d_bg = create_solid_d2d_brush( ctx->rt, def_bg );
        if (d2d_bg)
        {
            D2D1_ROUNDED_RECT rr;
            rr.rect = bounds;
            rr.radiusX = avg_r > 0.5f ? avg_r : 4.0f;
            rr.radiusY = avg_r > 0.5f ? avg_r : 4.0f;
            ID2D1HwndRenderTarget_FillRoundedRectangle( ctx->rt, &rr, d2d_bg );
            ID2D1Brush_Release( d2d_bg );
        }
    }
    else if (is_textbox)
    {
        D2D1_COLOR_F def_bg = ctx->is_dark_theme
            ? make_d2d_color( 0.16f, 0.16f, 0.16f, ctx->effective_opacity )
            : make_d2d_color( 1.00f, 1.00f, 1.00f, ctx->effective_opacity );
        ID2D1Brush *d2d_bg = create_solid_d2d_brush( ctx->rt, def_bg );
        if (d2d_bg)
        {
            D2D1_ROUNDED_RECT rr;
            rr.rect = bounds;
            rr.radiusX = avg_r > 0.5f ? avg_r : 4.0f;
            rr.radiusY = avg_r > 0.5f ? avg_r : 4.0f;
            ID2D1HwndRenderTarget_FillRoundedRectangle( ctx->rt, &rr, d2d_bg );
            ID2D1Brush_Release( d2d_bg );
        }
    }

    /* Interactive hover / pressed feedback for templateless ButtonBase */
    if (is_button && (elem == ctx->hovered || elem == ctx->pressed))
    {
        FLOAT alpha = (elem == ctx->pressed) ? 0.18f : 0.08f;
        D2D1_COLOR_F tint = ctx->is_dark_theme
            ? make_d2d_color( 1.0f, 1.0f, 1.0f, alpha * ctx->effective_opacity )
            : make_d2d_color( 0.0f, 0.0f, 0.0f, alpha * ctx->effective_opacity );
        ID2D1Brush *d2d_tint = create_solid_d2d_brush( ctx->rt, tint );
        if (d2d_tint)
        {
            D2D1_ROUNDED_RECT rr;
            rr.rect = bounds;
            rr.radiusX = avg_r > 0.5f ? avg_r : 4.0f;
            rr.radiusY = avg_r > 0.5f ? avg_r : 4.0f;
            ID2D1HwndRenderTarget_FillRoundedRectangle( ctx->rt, &rr, d2d_tint );
            ID2D1Brush_Release( d2d_tint );
        }
    }

    if (bb)
    {
        ID2D1Brush *d2d_bb = create_d2d_brush( ctx->state, ctx->rt, bb, bounds, ctx->effective_opacity );
        if (d2d_bb)
        {
            draw_box_border( ctx->rt, bounds, bt, cr, d2d_bb );
            ID2D1Brush_Release( d2d_bb );
        }
        IBrush_Release( bb );
    }
    else if (is_textbox || (is_button && !has_bg))
    {
        D2D1_COLOR_F def_bb;
        ID2D1Brush *d2d_bb;
        if (is_textbox && elem == ctx->focused)
            def_bb = make_d2d_color( 0.00f, 0.47f, 0.84f, ctx->effective_opacity );
        else
            def_bb = ctx->is_dark_theme
                ? make_d2d_color( 0.35f, 0.35f, 0.35f, ctx->effective_opacity )
                : make_d2d_color( 0.82f, 0.82f, 0.82f, ctx->effective_opacity );
        d2d_bb = create_solid_d2d_brush( ctx->rt, def_bb );
        if (d2d_bb)
        {
            Thickness def_bt = { 1.0, 1.0, 1.0, 1.0 };
            if (is_textbox && elem == ctx->focused)
                def_bt.Left = def_bt.Top = def_bt.Right = def_bt.Bottom = 2.0;
            draw_box_border( ctx->rt, bounds, def_bt, cr, d2d_bb );
            ID2D1Brush_Release( d2d_bb );
        }
    }
}

static void skip_path_ws( const WCHAR **p )
{
    while (**p == ' ' || **p == '\t' || **p == '\r' || **p == '\n' || **p == ',')
        (*p)++;
}

static BOOL parse_path_float( const WCHAR **p, FLOAT *out )
{
    WCHAR *end = NULL;
    double v;
    skip_path_ws( p );
    if (!**p) return FALSE;
    v = wcstod( *p, &end );
    if (!end || end == *p) return FALSE;
    *p = end;
    *out = (FLOAT)v;
    return TRUE;
}

static BOOL build_d2d_path_from_svg( ID2D1Factory *factory, const WCHAR *d, ID2D1PathGeometry **out_geom )
{
    ID2D1PathGeometry *pg = NULL;
    ID2D1GeometrySink *sink = NULL;
    const WCHAR *p = d;
    WCHAR cmd = 0;
    FLOAT cx = 0.0f, cy = 0.0f, sx = 0.0f, sy = 0.0f;
    FLOAT last_c2x = 0.0f, last_c2y = 0.0f;
    BOOL has_c2 = FALSE, in_fig = FALSE;

    if (!factory || !d || !*d || !out_geom) return FALSE;
    *out_geom = NULL;
    if (FAILED(ID2D1Factory_CreatePathGeometry( factory, &pg )) || !pg) return FALSE;
    if (FAILED(ID2D1PathGeometry_Open( pg, &sink )) || !sink)
    {
        ID2D1PathGeometry_Release( pg );
        return FALSE;
    }

    ID2D1GeometrySink_SetFillMode( sink, D2D1_FILL_MODE_ALTERNATE );

    while (*p)
    {
        skip_path_ws( &p );
        if (!*p) break;

        if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z'))
        {
            cmd = *p++;
            if (cmd == 'F' || cmd == 'f')
            {
                skip_path_ws( &p );
                if (*p == '1') { ID2D1GeometrySink_SetFillMode( sink, D2D1_FILL_MODE_WINDING ); p++; }
                else if (*p == '0') { ID2D1GeometrySink_SetFillMode( sink, D2D1_FILL_MODE_ALTERNATE ); p++; }
                cmd = 0;
                continue;
            }
            if (cmd == 'Z' || cmd == 'z')
            {
                if (in_fig)
                {
                    ID2D1GeometrySink_EndFigure( sink, D2D1_FIGURE_END_CLOSED );
                    in_fig = FALSE;
                }
                cx = sx; cy = sy;
                has_c2 = FALSE;
                cmd = 0;
                continue;
            }
        }
        if (!cmd) break;

        switch (cmd)
        {
        case 'M':
        case 'm':
        {
            FLOAT x, y;
            if (!parse_path_float( &p, &x ) || !parse_path_float( &p, &y )) { cmd = 0; break; }
            if (cmd == 'm') { x += cx; y += cy; }
            if (in_fig) ID2D1GeometrySink_EndFigure( sink, D2D1_FIGURE_END_OPEN );
            {
                D2D1_POINT_2F pt = { x, y };
                ID2D1GeometrySink_BeginFigure( sink, pt, D2D1_FIGURE_BEGIN_FILLED );
                in_fig = TRUE;
            }
            cx = sx = x; cy = sy = y;
            has_c2 = FALSE;
            cmd = (cmd == 'M') ? 'L' : 'l';
            break;
        }
        case 'L':
        case 'l':
        {
            FLOAT x, y;
            if (!parse_path_float( &p, &x ) || !parse_path_float( &p, &y )) { cmd = 0; break; }
            if (cmd == 'l') { x += cx; y += cy; }
            if (!in_fig) { D2D1_POINT_2F pt = { cx, cy }; ID2D1GeometrySink_BeginFigure( sink, pt, D2D1_FIGURE_BEGIN_FILLED ); in_fig = TRUE; }
            {
                D2D1_POINT_2F pt = { x, y };
                ID2D1GeometrySink_AddLine( sink, pt );
            }
            cx = x; cy = y;
            has_c2 = FALSE;
            break;
        }
        case 'H':
        case 'h':
        {
            FLOAT x;
            if (!parse_path_float( &p, &x )) { cmd = 0; break; }
            if (cmd == 'h') x += cx;
            if (!in_fig) { D2D1_POINT_2F pt = { cx, cy }; ID2D1GeometrySink_BeginFigure( sink, pt, D2D1_FIGURE_BEGIN_FILLED ); in_fig = TRUE; }
            {
                D2D1_POINT_2F pt = { x, cy };
                ID2D1GeometrySink_AddLine( sink, pt );
            }
            cx = x;
            has_c2 = FALSE;
            break;
        }
        case 'V':
        case 'v':
        {
            FLOAT y;
            if (!parse_path_float( &p, &y )) { cmd = 0; break; }
            if (cmd == 'v') y += cy;
            if (!in_fig) { D2D1_POINT_2F pt = { cx, cy }; ID2D1GeometrySink_BeginFigure( sink, pt, D2D1_FIGURE_BEGIN_FILLED ); in_fig = TRUE; }
            {
                D2D1_POINT_2F pt = { cx, y };
                ID2D1GeometrySink_AddLine( sink, pt );
            }
            cy = y;
            has_c2 = FALSE;
            break;
        }
        case 'C':
        case 'c':
        {
            FLOAT x1, y1, x2, y2, x, y;
            if (!parse_path_float( &p, &x1 ) || !parse_path_float( &p, &y1 ) ||
                !parse_path_float( &p, &x2 ) || !parse_path_float( &p, &y2 ) ||
                !parse_path_float( &p, &x )  || !parse_path_float( &p, &y )) { cmd = 0; break; }
            if (cmd == 'c') { x1 += cx; y1 += cy; x2 += cx; y2 += cy; x += cx; y += cy; }
            if (!in_fig) { D2D1_POINT_2F pt = { cx, cy }; ID2D1GeometrySink_BeginFigure( sink, pt, D2D1_FIGURE_BEGIN_FILLED ); in_fig = TRUE; }
            {
                D2D1_BEZIER_SEGMENT seg = { { x1, y1 }, { x2, y2 }, { x, y } };
                ID2D1GeometrySink_AddBezier( sink, &seg );
            }
            last_c2x = x2; last_c2y = y2; has_c2 = TRUE;
            cx = x; cy = y;
            break;
        }
        case 'S':
        case 's':
        {
            FLOAT x2, y2, x, y, x1, y1;
            if (!parse_path_float( &p, &x2 ) || !parse_path_float( &p, &y2 ) ||
                !parse_path_float( &p, &x )  || !parse_path_float( &p, &y )) { cmd = 0; break; }
            x1 = has_c2 ? (2.0f * cx - last_c2x) : cx;
            y1 = has_c2 ? (2.0f * cy - last_c2y) : cy;
            if (cmd == 's') { x2 += cx; y2 += cy; x += cx; y += cy; }
            if (!in_fig) { D2D1_POINT_2F pt = { cx, cy }; ID2D1GeometrySink_BeginFigure( sink, pt, D2D1_FIGURE_BEGIN_FILLED ); in_fig = TRUE; }
            {
                D2D1_BEZIER_SEGMENT seg = { { x1, y1 }, { x2, y2 }, { x, y } };
                ID2D1GeometrySink_AddBezier( sink, &seg );
            }
            last_c2x = x2; last_c2y = y2; has_c2 = TRUE;
            cx = x; cy = y;
            break;
        }
        case 'Q':
        case 'q':
        {
            FLOAT x1, y1, x, y;
            if (!parse_path_float( &p, &x1 ) || !parse_path_float( &p, &y1 ) ||
                !parse_path_float( &p, &x )  || !parse_path_float( &p, &y )) { cmd = 0; break; }
            if (cmd == 'q') { x1 += cx; y1 += cy; x += cx; y += cy; }
            if (!in_fig) { D2D1_POINT_2F pt = { cx, cy }; ID2D1GeometrySink_BeginFigure( sink, pt, D2D1_FIGURE_BEGIN_FILLED ); in_fig = TRUE; }
            {
                D2D1_QUADRATIC_BEZIER_SEGMENT seg = { { x1, y1 }, { x, y } };
                ID2D1GeometrySink_AddQuadraticBezier( sink, &seg );
            }
            last_c2x = x1; last_c2y = y1; has_c2 = TRUE;
            cx = x; cy = y;
            break;
        }
        case 'A':
        case 'a':
        {
            FLOAT rx, ry, rot, large_arc, sweep, x, y;
            if (!parse_path_float( &p, &rx ) || !parse_path_float( &p, &ry ) ||
                !parse_path_float( &p, &rot ) || !parse_path_float( &p, &large_arc ) ||
                !parse_path_float( &p, &sweep ) || !parse_path_float( &p, &x ) ||
                !parse_path_float( &p, &y )) { cmd = 0; break; }
            if (cmd == 'a') { x += cx; y += cy; }
            if (!in_fig) { D2D1_POINT_2F pt = { cx, cy }; ID2D1GeometrySink_BeginFigure( sink, pt, D2D1_FIGURE_BEGIN_FILLED ); in_fig = TRUE; }
            {
                D2D1_ARC_SEGMENT seg;
                seg.point.x = x; seg.point.y = y;
                seg.size.width = fabsf( rx ); seg.size.height = fabsf( ry );
                seg.rotationAngle = rot;
                seg.sweepDirection = (sweep != 0.0f) ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE;
                seg.arcSize = (large_arc != 0.0f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
                ID2D1GeometrySink_AddArc( sink, &seg );
            }
            cx = x; cy = y;
            has_c2 = FALSE;
            break;
        }
        default:
            cmd = 0;
            break;
        }
    }

    if (in_fig) ID2D1GeometrySink_EndFigure( sink, D2D1_FIGURE_END_OPEN );
    ID2D1GeometrySink_Close( sink );
    ID2D1GeometrySink_Release( sink );
    *out_geom = pg;
    return TRUE;
}

static void render_d2d_geometry_fit( struct xaml_render_context *ctx, ID2D1Geometry *d2d_geom,
                                     D2D1_RECT_F bounds, ID2D1Brush *fill, ID2D1Brush *stroke,
                                     FLOAT stroke_t, Stretch stretch )
{
    D2D1_RECT_F gb;
    D2D1_MATRIX_3X2_F prev_m, fit_m, comb_m;
    FLOAT bw = bounds.right - bounds.left, bh = bounds.bottom - bounds.top;
    FLOAT gw, gh;

    if (!ctx || !ctx->rt || !d2d_geom || (!fill && !stroke)) return;
    if (FAILED(ID2D1Geometry_GetBounds( d2d_geom, NULL, &gb ))) return;
    gw = gb.right - gb.left;
    gh = gb.bottom - gb.top;

    fit_m = d2d_matrix_identity();
    if (stretch != Stretch_None && gw > 0.001f && gh > 0.001f && bw > 0.0f && bh > 0.0f)
    {
        FLOAT sx = bw / gw, sy = bh / gh, tx, ty;
        if (stretch == Stretch_Uniform || stretch == Stretch_UniformToFill)
        {
            FLOAT sc = (stretch == Stretch_Uniform) ? (sx < sy ? sx : sy) : (sx > sy ? sx : sy);
            sx = sc; sy = sc;
        }
        tx = bounds.left + (bw - gw * sx) * 0.5f - gb.left * sx;
        ty = bounds.top + (bh - gh * sy) * 0.5f - gb.top * sy;
        fit_m._11 = sx; fit_m._22 = sy; fit_m._31 = tx; fit_m._32 = ty;
    }

    ID2D1HwndRenderTarget_GetTransform( ctx->rt, &prev_m );
    comb_m = d2d_matrix_multiply( &fit_m, &prev_m );
    ID2D1HwndRenderTarget_SetTransform( ctx->rt, &comb_m );
    if (fill) ID2D1HwndRenderTarget_FillGeometry( ctx->rt, d2d_geom, fill, NULL );
    if (stroke && stroke_t > 0.0f) ID2D1HwndRenderTarget_DrawGeometry( ctx->rt, d2d_geom, stroke, stroke_t, NULL );
    ID2D1HwndRenderTarget_SetTransform( ctx->rt, &prev_m );
}

static void render_xaml_geometry( struct xaml_render_context *ctx, IGeometry *geom, const WCHAR *path_str,
                                  D2D1_RECT_F bounds, ID2D1Brush *fill, ID2D1Brush *stroke,
                                  FLOAT stroke_t, Stretch stretch )
{
    ID2D1Factory *factory = ensure_d2d_factory();
    if (!factory || (!fill && !stroke)) return;

    if (geom)
    {
        IRectangleGeometry *rg = NULL;
        IEllipseGeometry *eg = NULL;
        ILineGeometry *lg = NULL;
        if (SUCCEEDED(IGeometry_QueryInterface( geom, &IID_IRectangleGeometry, (void **)&rg )) && rg)
        {
            Rect r;
            if (SUCCEEDED(IRectangleGeometry_get_Rect( rg, &r )))
            {
                D2D1_RECT_F dr = { r.X, r.Y, r.X + r.Width, r.Y + r.Height };
                if (fill) ID2D1HwndRenderTarget_FillRectangle( ctx->rt, &dr, fill );
                if (stroke && stroke_t > 0.0f) ID2D1HwndRenderTarget_DrawRectangle( ctx->rt, &dr, stroke, stroke_t, NULL );
            }
            IRectangleGeometry_Release( rg );
            return;
        }
        if (SUCCEEDED(IGeometry_QueryInterface( geom, &IID_IEllipseGeometry, (void **)&eg )) && eg)
        {
            Point c = { 0, 0 }; DOUBLE rx = 0, ry = 0;
            IEllipseGeometry_get_Center( eg, &c );
            IEllipseGeometry_get_RadiusX( eg, &rx );
            IEllipseGeometry_get_RadiusY( eg, &ry );
            {
                D2D1_ELLIPSE de = { { c.X, c.Y }, (FLOAT)rx, (FLOAT)ry };
                if (fill) ID2D1HwndRenderTarget_FillEllipse( ctx->rt, &de, fill );
                if (stroke && stroke_t > 0.0f) ID2D1HwndRenderTarget_DrawEllipse( ctx->rt, &de, stroke, stroke_t, NULL );
            }
            IEllipseGeometry_Release( eg );
            return;
        }
        if (SUCCEEDED(IGeometry_QueryInterface( geom, &IID_ILineGeometry, (void **)&lg )) && lg)
        {
            Point p1 = { 0, 0 }, p2 = { 0, 0 };
            ILineGeometry_get_StartPoint( lg, &p1 );
            ILineGeometry_get_EndPoint( lg, &p2 );
            if (stroke && stroke_t > 0.0f)
            {
                D2D1_POINT_2F dp1 = { p1.X, p1.Y }, dp2 = { p2.X, p2.Y };
                ID2D1HwndRenderTarget_DrawLine( ctx->rt, dp1, dp2, stroke, stroke_t, NULL );
            }
            ILineGeometry_Release( lg );
            return;
        }
    }

    if (path_str && *path_str)
    {
        ID2D1PathGeometry *pg = NULL;
        if (build_d2d_path_from_svg( factory, path_str, &pg ) && pg)
        {
            render_d2d_geometry_fit( ctx, (ID2D1Geometry *)pg, bounds, fill, stroke, stroke_t, stretch );
            ID2D1PathGeometry_Release( pg );
        }
    }
}

static void render_shape( struct xaml_render_context *ctx, struct xaml_uielement *elem,
                          IShape *shape, D2D1_RECT_F bounds )
{
    IBrush *fill = NULL, *stroke = NULL;
    ID2D1Brush *d2d_fill = NULL, *d2d_stroke = NULL;
    DOUBLE stroke_t = 1.0;
    Stretch stretch = Stretch_None;
    IRectangle *rect = NULL;
    IEllipse *ell = NULL;
    ILine *line = NULL;
    IPath *path = NULL;

    IShape_get_Fill( shape, &fill );
    IShape_get_Stroke( shape, &stroke );
    IShape_get_StrokeThickness( shape, &stroke_t );
    IShape_get_Stretch( shape, &stretch );

    if (fill) d2d_fill = create_d2d_brush( ctx->state, ctx->rt, fill, bounds, ctx->effective_opacity );
    if (stroke && stroke_t > 0.0) d2d_stroke = create_d2d_brush( ctx->state, ctx->rt, stroke, bounds, ctx->effective_opacity );

    if (elem->obj.outer && SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IRectangle, (void **)&rect )) && rect)
    {
        DOUBLE rx = 0.0, ry = 0.0;
        IRectangle_get_RadiusX( rect, &rx );
        IRectangle_get_RadiusY( rect, &ry );
        if (rx > 0.0 || ry > 0.0)
        {
            D2D1_ROUNDED_RECT rr;
            rr.rect = bounds;
            rr.radiusX = (FLOAT)rx;
            rr.radiusY = (FLOAT)ry;
            if (d2d_fill) ID2D1HwndRenderTarget_FillRoundedRectangle( ctx->rt, &rr, d2d_fill );
            if (d2d_stroke) ID2D1HwndRenderTarget_DrawRoundedRectangle( ctx->rt, &rr, d2d_stroke, (FLOAT)stroke_t, NULL );
        }
        else
        {
            if (d2d_fill) ID2D1HwndRenderTarget_FillRectangle( ctx->rt, &bounds, d2d_fill );
            if (d2d_stroke) ID2D1HwndRenderTarget_DrawRectangle( ctx->rt, &bounds, d2d_stroke, (FLOAT)stroke_t, NULL );
        }
        IRectangle_Release( rect );
    }
    else if (elem->obj.outer && SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IEllipse, (void **)&ell )) && ell)
    {
        D2D1_ELLIPSE de;
        de.point.x = (bounds.left + bounds.right) * 0.5f;
        de.point.y = (bounds.top + bounds.bottom) * 0.5f;
        de.radiusX = (bounds.right - bounds.left) * 0.5f;
        de.radiusY = (bounds.bottom - bounds.top) * 0.5f;
        if (d2d_fill) ID2D1HwndRenderTarget_FillEllipse( ctx->rt, &de, d2d_fill );
        if (d2d_stroke) ID2D1HwndRenderTarget_DrawEllipse( ctx->rt, &de, d2d_stroke, (FLOAT)stroke_t, NULL );
        IEllipse_Release( ell );
    }
    else if (elem->obj.outer && SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_ILine, (void **)&line )) && line)
    {
        DOUBLE x1 = 0.0, y1 = 0.0, x2 = 0.0, y2 = 0.0;
        D2D1_POINT_2F p1, p2;
        ILine_get_X1( line, &x1 );
        ILine_get_Y1( line, &y1 );
        ILine_get_X2( line, &x2 );
        ILine_get_Y2( line, &y2 );
        p1.x = (FLOAT)x1; p1.y = (FLOAT)y1;
        p2.x = (FLOAT)x2; p2.y = (FLOAT)y2;
        if (d2d_stroke) ID2D1HwndRenderTarget_DrawLine( ctx->rt, p1, p2, d2d_stroke, (FLOAT)stroke_t, NULL );
        ILine_Release( line );
    }
    else if (elem->obj.outer && SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IPath, (void **)&path )) && path)
    {
        IGeometry *geom = NULL;
        HSTRING pstr_hs = NULL;
        IPath_get_Data( path, &geom );
        if (!geom)
        {
            struct xaml_dp *dp = xaml_dp_find_by_name( RuntimeClass_Windows_UI_Xaml_Shapes_Path, L"Data" );
            if (dp)
            {
                IInspectable *dpv = NULL;
                if (SUCCEEDED(xaml_object_get_value( &elem->obj, &dp->IDependencyProperty_iface, &dpv )) && dpv)
                {
                    xaml_unbox_string( dpv, &pstr_hs );
                    IInspectable_Release( dpv );
                }
            }
        }
        render_xaml_geometry( ctx, geom, pstr_hs ? WindowsGetStringRawBuffer( pstr_hs, NULL ) : NULL,
                              bounds, d2d_fill, d2d_stroke, (FLOAT)stroke_t, stretch );
        if (pstr_hs) WindowsDeleteString( pstr_hs );
        if (geom) IGeometry_Release( geom );
        IPath_Release( path );
    }

    if (d2d_fill) ID2D1Brush_Release( d2d_fill );
    if (d2d_stroke) ID2D1Brush_Release( d2d_stroke );
    if (fill) IBrush_Release( fill );
    if (stroke) IBrush_Release( stroke );
}

static void render_append_wstr( WCHAR **acc, UINT32 *len, UINT32 *cap, const WCHAR *src, UINT32 slen )
{
    if (!src || !slen) return;
    if (*len + slen + 1 > *cap)
    {
        UINT32 nc = (*len + slen + 1) * 2;
        WCHAR *na = realloc( *acc, nc * sizeof(WCHAR) );
        if (!na) return;
        *acc = na;
        *cap = nc;
    }
    memcpy( *acc + *len, src, slen * sizeof(WCHAR) );
    *len += slen;
    (*acc)[*len] = 0;
}

static void collect_inlines_recursive( IVector_Inline *inlines, WCHAR **acc, UINT32 *len, UINT32 *cap, int depth )
{
    UINT32 count = 0, i;
    if (!inlines || depth > 16) return;
    IVector_Inline_get_Size( inlines, &count );
    for (i = 0; i < count; i++)
    {
        IInline *inl = NULL;
        if (SUCCEEDED(IVector_Inline_GetAt( inlines, i, &inl )) && inl)
        {
            IRun *run = NULL;
            ISpan *span = NULL;
            ILineBreak *lb = NULL;
            if (SUCCEEDED(IInline_QueryInterface( inl, &IID_IRun, (void **)&run )) && run)
            {
                HSTRING rt = NULL;
                if (SUCCEEDED(IRun_get_Text( run, &rt )) && rt)
                {
                    UINT32 rlen = 0;
                    const WCHAR *rb = WindowsGetStringRawBuffer( rt, &rlen );
                    render_append_wstr( acc, len, cap, rb, rlen );
                    WindowsDeleteString( rt );
                }
                IRun_Release( run );
            }
            else if (SUCCEEDED(IInline_QueryInterface( inl, &IID_ISpan, (void **)&span )) && span)
            {
                IVector_Inline *sub = NULL;
                if (SUCCEEDED(ISpan_get_Inlines( span, &sub )) && sub)
                {
                    collect_inlines_recursive( sub, acc, len, cap, depth + 1 );
                    IVector_Inline_Release( sub );
                }
                ISpan_Release( span );
            }
            else if (SUCCEEDED(IInline_QueryInterface( inl, &IID_ILineBreak, (void **)&lb )) && lb)
            {
                render_append_wstr( acc, len, cap, L"\n", 1 );
                ILineBreak_Release( lb );
            }
            IInline_Release( inl );
        }
    }
}

static WCHAR *collect_textblock_inlines( ITextBlock *tb, UINT32 *out_len )
{
    IVector_Inline *inlines = NULL;
    UINT32 cap = 64, len = 0;
    WCHAR *acc = NULL;

    if (out_len) *out_len = 0;
    if (FAILED(ITextBlock_get_Inlines( tb, &inlines )) || !inlines) return NULL;
    acc = malloc( cap * sizeof(WCHAR) );
    if (acc)
    {
        acc[0] = 0;
        collect_inlines_recursive( inlines, &acc, &len, &cap, 0 );
        if (!len) { free( acc ); acc = NULL; }
    }
    IVector_Inline_Release( inlines );
    if (out_len) *out_len = len;
    return acc;
}

static WCHAR *collect_richtextblock_blocks( IRichTextBlock *rtb, UINT32 *out_len )
{
    IVector_Block *blocks = NULL;
    UINT32 bcount = 0, bi, cap = 64, len = 0;
    WCHAR *acc = NULL;

    if (out_len) *out_len = 0;
    if (FAILED(IRichTextBlock_get_Blocks( rtb, &blocks )) || !blocks) return NULL;
    IVector_Block_get_Size( blocks, &bcount );
    if (bcount)
    {
        acc = malloc( cap * sizeof(WCHAR) );
        if (acc)
        {
            acc[0] = 0;
            for (bi = 0; bi < bcount; bi++)
            {
                IBlock *blk = NULL;
                if (SUCCEEDED(IVector_Block_GetAt( blocks, bi, &blk )) && blk)
                {
                    IParagraph *para = NULL;
                    if (SUCCEEDED(IBlock_QueryInterface( blk, &IID_IParagraph, (void **)&para )) && para)
                    {
                        IVector_Inline *inls = NULL;
                        if (SUCCEEDED(IParagraph_get_Inlines( para, &inls )) && inls)
                        {
                            UINT32 before = len;
                            if (len > 0 && acc[len - 1] != '\n')
                                render_append_wstr( &acc, &len, &cap, L"\n", 1 );
                            collect_inlines_recursive( inls, &acc, &len, &cap, 0 );
                            if (len == before + 1 && before > 0 && acc[before] == '\n')
                            {
                                len = before;
                                acc[len] = 0;
                            }
                            IVector_Inline_Release( inls );
                        }
                        IParagraph_Release( para );
                    }
                    IBlock_Release( blk );
                }
            }
            if (!len) { free( acc ); acc = NULL; }
        }
    }
    IVector_Block_Release( blocks );
    if (out_len) *out_len = len;
    return acc;
}

static void inherit_ancestor_text_props( struct xaml_uielement *elem, IBrush **fg,
                                         DOUBLE *font_size, IFontFamily **ff )
{
    struct xaml_uielement *cur;
    int depth = 0;

    if (!elem) return;
    for (cur = elem->parent; cur && depth < 32; cur = cur->parent, depth++)
    {
        if (!cur->obj.outer) continue;
        if ((!fg || *fg) && (!ff || *ff) && (!font_size || *font_size != 14.0)) break;

        {
            IControl *ctrl = NULL;
            IContentPresenter *cp = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IControl, (void **)&ctrl )) && ctrl)
            {
                if (fg && !*fg) IControl_get_Foreground( ctrl, fg );
                if (ff && !*ff) IControl_get_FontFamily( ctrl, ff );
                if (font_size && *font_size == 14.0)
                {
                    DOUBLE cfs = 14.0;
                    if (SUCCEEDED(IControl_get_FontSize( ctrl, &cfs )) && cfs > 0.0 && cfs != 14.0)
                        *font_size = cfs;
                }
                IControl_Release( ctrl );
            }
            else if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IContentPresenter, (void **)&cp )) && cp)
            {
                if (fg && !*fg) IContentPresenter_get_Foreground( cp, fg );
                if (ff && !*ff) IContentPresenter_get_FontFamily( cp, ff );
                if (font_size && *font_size == 14.0)
                {
                    DOUBLE cfs = 14.0;
                    if (SUCCEEDED(IContentPresenter_get_FontSize( cp, &cfs )) && cfs > 0.0 && cfs != 14.0)
                        *font_size = cfs;
                }
                IContentPresenter_Release( cp );
            }
        }
    }
}

static void render_textblock( struct xaml_render_context *ctx, struct xaml_uielement *elem,
                              ITextBlock *tb, D2D1_RECT_F bounds )
{
    HSTRING text = NULL;
    const WCHAR *buf;
    WCHAR *inl_buf = NULL;
    UINT32 len = 0;
    IBrush *fg = NULL;
    IFontFamily *ff = NULL;
    DOUBLE font_size = 14.0;
    FontWeight fw = { 400 };
    FontStyle fs = FontStyle_Normal;
    TextAlignment align = TextAlignment_Left;
    TextWrapping wrap = TextWrapping_NoWrap;
    Thickness pad;
    D2D1_RECT_F text_rc;

    memset( &pad, 0, sizeof(pad) );
    ITextBlock_get_Text( tb, &text );
    buf = text ? WindowsGetStringRawBuffer( text, &len ) : NULL;
    if (!buf || !len)
    {
        inl_buf = collect_textblock_inlines( tb, &len );
        buf = inl_buf;
    }
    if (!buf || !len)
    {
        if (text) WindowsDeleteString( text );
        free( inl_buf );
        return;
    }

    xaml_text_block_get_local_style( tb, &fg, &ff );
    ITextBlock_get_FontSize( tb, &font_size );
    ITextBlock_get_FontWeight( tb, &fw );
    ITextBlock_get_FontStyle( tb, &fs );
    ITextBlock_get_TextAlignment( tb, &align );
    ITextBlock_get_TextWrapping( tb, &wrap );
    ITextBlock_get_Padding( tb, &pad );

    inherit_ancestor_text_props( elem, &fg, &font_size, &ff );

    text_rc.left   = bounds.left + (FLOAT)pad.Left;
    text_rc.top    = bounds.top + (FLOAT)pad.Top;
    text_rc.right  = bounds.right - (FLOAT)pad.Right;
    text_rc.bottom = bounds.bottom - (FLOAT)pad.Bottom;

    {
        BOOL clip_tb = FALSE;
        ITextBlock2 *tb2 = NULL;
        if (bounds.right > bounds.left && bounds.bottom > bounds.top &&
            SUCCEEDED(ITextBlock_QueryInterface( tb, &IID_ITextBlock2, (void **)&tb2 )) && tb2)
        {
            INT32 ml = 0;
            if (SUCCEEDED(ITextBlock2_get_MaxLines( tb2, &ml )) && ml > 0)
                clip_tb = TRUE;
            ITextBlock2_Release( tb2 );
        }
        if (clip_tb)
            ID2D1HwndRenderTarget_PushAxisAlignedClip( ctx->rt, &bounds, D2D1_ANTIALIAS_MODE_ALIASED );
        draw_formatted_text( ctx, buf, len, text_rc, fg, font_size, ff, fw, fs,
                             align, DWRITE_PARAGRAPH_ALIGNMENT_NEAR, wrap, 1.0f, FALSE );
        if (clip_tb)
            ID2D1HwndRenderTarget_PopAxisAlignedClip( ctx->rt );
    }

    if (fg) IBrush_Release( fg );
    if (ff) IFontFamily_Release( ff );
    if (text) WindowsDeleteString( text );
    free( inl_buf );
}

static void render_richtextblock( struct xaml_render_context *ctx, struct xaml_uielement *elem,
                                  IRichTextBlock *rtb, D2D1_RECT_F bounds )
{
    WCHAR *buf = NULL;
    UINT32 len = 0;
    IBrush *fg = NULL;
    IFontFamily *ff = NULL;
    DOUBLE font_size = 14.0;
    FontWeight fw = { 400 };
    FontStyle fs = FontStyle_Normal;
    TextAlignment align = TextAlignment_Left;
    TextWrapping wrap = TextWrapping_Wrap;
    Thickness pad;
    D2D1_RECT_F text_rc;
    BOOL clip_rtb = FALSE;
    IRichTextBlock2 *rtb2 = NULL;

    memset( &pad, 0, sizeof(pad) );
    buf = collect_richtextblock_blocks( rtb, &len );
    if (!buf || !len) { free( buf ); return; }

    xaml_rich_text_block_get_local_style( rtb, &fg, &ff );
    IRichTextBlock_get_FontSize( rtb, &font_size );
    IRichTextBlock_get_FontWeight( rtb, &fw );
    IRichTextBlock_get_FontStyle( rtb, &fs );
    IRichTextBlock_get_TextAlignment( rtb, &align );
    IRichTextBlock_get_TextWrapping( rtb, &wrap );
    IRichTextBlock_get_Padding( rtb, &pad );

    inherit_ancestor_text_props( elem, &fg, &font_size, &ff );

    text_rc.left   = bounds.left + (FLOAT)pad.Left;
    text_rc.top    = bounds.top + (FLOAT)pad.Top;
    text_rc.right  = bounds.right - (FLOAT)pad.Right;
    text_rc.bottom = bounds.bottom - (FLOAT)pad.Bottom;

    if (bounds.right > bounds.left && bounds.bottom > bounds.top &&
        SUCCEEDED(IRichTextBlock_QueryInterface( rtb, &IID_IRichTextBlock2, (void **)&rtb2 )) && rtb2)
    {
        INT32 ml = 0;
        if (SUCCEEDED(IRichTextBlock2_get_MaxLines( rtb2, &ml )) && ml > 0)
            clip_rtb = TRUE;
        IRichTextBlock2_Release( rtb2 );
    }
    if (clip_rtb)
        ID2D1HwndRenderTarget_PushAxisAlignedClip( ctx->rt, &bounds, D2D1_ANTIALIAS_MODE_ALIASED );
    draw_formatted_text( ctx, buf, len, text_rc, fg, font_size, ff, fw, fs,
                         align, DWRITE_PARAGRAPH_ALIGNMENT_NEAR, wrap, 1.0f, FALSE );
    if (clip_rtb)
        ID2D1HwndRenderTarget_PopAxisAlignedClip( ctx->rt );

    if (fg) IBrush_Release( fg );
    if (ff) IFontFamily_Release( ff );
    free( buf );
}

static void render_font_icon( struct xaml_render_context *ctx, struct xaml_uielement *elem,
                              IFontIcon *fi, D2D1_RECT_F bounds )
{
    HSTRING glyph = NULL;
    const WCHAR *buf;
    UINT32 len = 0;
    IBrush *fg = NULL;
    IFontFamily *ff = NULL;
    IIconElement *ie = NULL;
    DOUBLE font_size = 16.0;
    FontWeight fw = { 400 };
    FontStyle fs = FontStyle_Normal;

    IFontIcon_get_Glyph( fi, &glyph );
    buf = glyph ? WindowsGetStringRawBuffer( glyph, &len ) : NULL;
    if (!buf || !len) { if (glyph) WindowsDeleteString( glyph ); return; }

    IFontIcon_get_FontSize( fi, &font_size );
    IFontIcon_get_FontFamily( fi, &ff );
    IFontIcon_get_FontWeight( fi, &fw );
    IFontIcon_get_FontStyle( fi, &fs );
    if (SUCCEEDED(IFontIcon_QueryInterface( fi, &IID_IIconElement, (void **)&ie )) && ie)
    {
        IIconElement_get_Foreground( ie, &fg );
        IIconElement_Release( ie );
    }
    if (!fg) inherit_ancestor_text_props( elem, &fg, NULL, NULL );

    draw_formatted_text( ctx, buf, len, bounds, fg, font_size, ff, fw, fs,
                         TextAlignment_Center, DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
                         TextWrapping_NoWrap, 1.0f, FALSE );

    if (fg) IBrush_Release( fg );
    if (ff) IFontFamily_Release( ff );
    WindowsDeleteString( glyph );
}

static void render_symbol_icon( struct xaml_render_context *ctx, struct xaml_uielement *elem,
                                ISymbolIcon *si, D2D1_RECT_F bounds )
{
    Symbol sym = 0;
    WCHAR ch[2];
    IBrush *fg = NULL;
    IIconElement *ie = NULL;
    FontWeight fw = { 400 };
    HSTRING ff_hs = NULL;
    IFontFamily *ff = NULL;
    IFontFamilyFactory *fff = NULL;

    if (FAILED(ISymbolIcon_get_Symbol( si, &sym )) || !sym) return;
    ch[0] = (WCHAR)sym;
    ch[1] = 0;

    if (SUCCEEDED(ISymbolIcon_QueryInterface( si, &IID_IIconElement, (void **)&ie )) && ie)
    {
        IIconElement_get_Foreground( ie, &fg );
        IIconElement_Release( ie );
    }
    if (!fg) inherit_ancestor_text_props( elem, &fg, NULL, NULL );

    if (SUCCEEDED(WindowsCreateString( L"Segoe Fluent Icons, Segoe MDL2 Assets", 37, &ff_hs )))
    {
        HSTRING cls_hs = NULL;
        if (SUCCEEDED(WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Media_FontFamily,
                wcslen( RuntimeClass_Windows_UI_Xaml_Media_FontFamily ), &cls_hs )))
        {
            if (SUCCEEDED(RoGetActivationFactory( cls_hs, &IID_IFontFamilyFactory, (void **)&fff )) && fff)
            {
                IFontFamilyFactory_CreateInstanceWithName( fff, ff_hs, NULL, NULL, &ff );
                IFontFamilyFactory_Release( fff );
            }
            WindowsDeleteString( cls_hs );
        }
        WindowsDeleteString( ff_hs );
    }

    draw_formatted_text( ctx, ch, 1, bounds, fg, 16.0, ff, fw, FontStyle_Normal,
                         TextAlignment_Center, DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
                         TextWrapping_NoWrap, 1.0f, FALSE );

    if (ff) IFontFamily_Release( ff );
    if (fg) IBrush_Release( fg );
}

static void render_path_icon( struct xaml_render_context *ctx, struct xaml_uielement *elem,
                              IPathIcon *pi, D2D1_RECT_F bounds )
{
    IGeometry *geom = NULL;
    HSTRING pstr_hs = NULL;
    IBrush *fg = NULL;
    IIconElement *ie = NULL;
    ID2D1Brush *d2d_fg = NULL;

    IPathIcon_get_Data( pi, &geom );
    if (!geom && elem)
    {
        struct xaml_dp *dp = xaml_dp_find_by_name( RuntimeClass_Windows_UI_Xaml_Controls_PathIcon, L"Data" );
        if (dp)
        {
            IInspectable *dpv = NULL;
            if (SUCCEEDED(xaml_object_get_value( &elem->obj, &dp->IDependencyProperty_iface, &dpv )) && dpv)
            {
                xaml_unbox_string( dpv, &pstr_hs );
                IInspectable_Release( dpv );
            }
        }
    }
    if (!geom && !pstr_hs) return;

    if (SUCCEEDED(IPathIcon_QueryInterface( pi, &IID_IIconElement, (void **)&ie )) && ie)
    {
        IIconElement_get_Foreground( ie, &fg );
        IIconElement_Release( ie );
    }
    if (!fg) inherit_ancestor_text_props( elem, &fg, NULL, NULL );

    if (fg)
    {
        d2d_fg = create_d2d_brush( ctx->state, ctx->rt, fg, bounds, ctx->effective_opacity );
        IBrush_Release( fg );
    }
    else
    {
        D2D1_COLOR_F def_fg = ctx->is_dark_theme
            ? make_d2d_color( 0.96f, 0.96f, 0.96f, ctx->effective_opacity )
            : make_d2d_color( 0.10f, 0.10f, 0.10f, ctx->effective_opacity );
        d2d_fg = create_solid_d2d_brush( ctx->rt, def_fg );
    }

    if (d2d_fg)
    {
        render_xaml_geometry( ctx, geom, pstr_hs ? WindowsGetStringRawBuffer( pstr_hs, NULL ) : NULL,
                              bounds, d2d_fg, NULL, 0.0f, Stretch_Uniform );
        ID2D1Brush_Release( d2d_fg );
    }
    if (pstr_hs) WindowsDeleteString( pstr_hs );
    if (geom) IGeometry_Release( geom );
}

static IFontIcon *find_font_icon_descendant( struct xaml_uielement *elem, int depth )
{
    struct xaml_uielement *buf[32], **list = buf;
    UINT32 i, cc;
    IFontIcon *res = NULL;
    if (!elem || depth > 6) return NULL;
    if (elem->obj.outer)
    {
        IFontIcon *fi = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IFontIcon, (void **)&fi )) && fi)
            return fi;
    }
    cc = xaml_visual_collect_children( elem, buf, ARRAY_SIZE( buf ), &list );
    for (i = 0; i < cc && !res; i++)
        res = find_font_icon_descendant( list[i], depth + 1 );
    if (list != buf) free( list );
    return res;
}

static void render_animated_icon_fallback( struct xaml_render_context *ctx, struct xaml_uielement *elem,
                                           D2D1_RECT_F bounds )
{
    struct xaml_dp *fb_dp;
    IInspectable *fb_src = NULL;
    struct xaml_uielement *p, *gp;

    if (!ctx || !elem || !elem->obj.outer) return;

    /* 1. Standard WinUI 2.8 AnimatedIcon.FallbackIconSource */
    fb_dp = xaml_dp_find_by_name( L"Microsoft.UI.Xaml.Controls.AnimatedIcon", L"FallbackIconSource" );
    if (fb_dp && SUCCEEDED(xaml_object_get_value( &elem->obj, &fb_dp->IDependencyProperty_iface, &fb_src )) && fb_src)
    {
        IFontIconSource *fis = NULL;
        ISymbolIconSource *sis = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( fb_src, &IID_IFontIconSource, (void **)&fis )) && fis)
        {
            HSTRING glyph = NULL;
            IFontFamily *ff = NULL;
            IBrush *fg = NULL;
            DOUBLE fsz = 16.0;
            FontWeight fw = { 400 };
            FontStyle fs = FontStyle_Normal;
            IFontIconSource_get_Glyph( fis, &glyph );
            IFontIconSource_get_FontFamily( fis, &ff );
            IFontIconSource_get_FontSize( fis, &fsz );
            inherit_ancestor_text_props( elem, &fg, NULL, NULL );
            if (glyph && WindowsGetStringLen( glyph ) > 0)
            {
                UINT32 len = 0;
                const WCHAR *buf = WindowsGetStringRawBuffer( glyph, &len );
                draw_formatted_text( ctx, buf, len, bounds, fg, fsz, ff, fw, fs,
                                     TextAlignment_Center, DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
                                     TextWrapping_NoWrap, 1.0f, FALSE );
            }
            if (glyph) WindowsDeleteString( glyph );
            if (ff) IFontFamily_Release( ff );
            if (fg) IBrush_Release( fg );
            IFontIconSource_Release( fis );
            IInspectable_Release( fb_src );
            return;
        }
        if (SUCCEEDED(IInspectable_QueryInterface( fb_src, &IID_ISymbolIconSource, (void **)&sis )) && sis)
        {
            Symbol sym = 0;
            if (SUCCEEDED(ISymbolIconSource_get_Symbol( sis, &sym )) && sym)
            {
                WCHAR ch[2] = { (WCHAR)sym, 0 };
                IBrush *fg = NULL;
                FontWeight fw = { 400 };
                inherit_ancestor_text_props( elem, &fg, NULL, NULL );
                draw_formatted_text( ctx, ch, 1, bounds, fg, 16.0, NULL, fw, FontStyle_Normal,
                                     TextAlignment_Center, DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
                                     TextWrapping_NoWrap, 1.0f, FALSE );
                if (fg) IBrush_Release( fg );
            }
            ISymbolIconSource_Release( sis );
            IInspectable_Release( fb_src );
            return;
        }
        IInspectable_Release( fb_src );
    }

    /* 2. If AnimatedIcon's Composition ShapeVisual has no rasterizable paths yet, check sibling static icon box */
    p = elem->parent;
    gp = p ? p->parent : NULL;
    if (gp)
    {
        struct xaml_uielement *buf[32], **list = buf;
        UINT32 i, cc = xaml_visual_collect_children( gp, buf, ARRAY_SIZE( buf ), &list );
        for (i = 0; i < cc; i++)
        {
            struct xaml_uielement *sib = list[i];
            struct xaml_frameworkelement *sfe;
            const WCHAR *sname;
            if (!sib || sib == p || sib->opacity < 0.5) continue;
            sfe = xaml_frameworkelement_from_inspectable( sib->obj.outer );
            sname = (sfe && sfe->name) ? WindowsGetStringRawBuffer( sfe->name, NULL ) : NULL;
            if (sname && (!wcscmp( sname, L"SelectedIconBox" ) || !wcscmp( sname, L"UnselectedIconBox" )))
            {
                IFontIcon *fi = find_font_icon_descendant( sib, 0 );
                if (fi)
                {
                    render_font_icon( ctx, elem, fi, bounds );
                    IFontIcon_Release( fi );
                    if (list != buf) free( list );
                    return;
                }
            }
        }
        if (list != buf) free( list );
    }
}

static void render_bitmap_icon( struct xaml_render_context *ctx, IBitmapIcon *bi, D2D1_RECT_F bounds )
{
    IUriRuntimeClass *uri = NULL;
    HSTRING uri_hs = NULL;
    struct xaml_bitmap_cache_entry *entry;

    if (FAILED(IBitmapIcon_get_UriSource( bi, &uri )) || !uri) return;
    if (FAILED(IUriRuntimeClass_get_AbsoluteUri( uri, &uri_hs )) || !uri_hs)
        IUriRuntimeClass_get_RawUri( uri, &uri_hs );
    IUriRuntimeClass_Release( uri );
    if (!uri_hs) return;

    entry = load_cached_bitmap( ctx->state, ctx->rt, WindowsGetStringRawBuffer( uri_hs, NULL ) );
    WindowsDeleteString( uri_hs );
    if (!entry || entry->load_failed || !entry->bitmap) return;

    ID2D1HwndRenderTarget_DrawBitmap( ctx->rt, entry->bitmap, &bounds, ctx->effective_opacity,
                                      D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, NULL );
}

static void render_textbox_text( struct xaml_render_context *ctx, struct xaml_uielement *elem,
                                 ITextBox *tb, IControl *ctrl, D2D1_RECT_F bounds )
{
    HSTRING text = NULL;
    const WCHAR *buf = NULL;
    UINT32 len = 0;
    BOOL is_placeholder = FALSE;
    IBrush *fg = NULL;
    IFontFamily *ff = NULL;
    DOUBLE font_size = 14.0;
    FontWeight fw = { 400 };
    FontStyle fs = FontStyle_Normal;
    TextAlignment align = TextAlignment_Left;
    TextWrapping wrap = TextWrapping_NoWrap;
    Thickness pad = { 8.0, 4.0, 8.0, 4.0 };
    D2D1_RECT_F text_rc;

    ITextBox_get_Text( tb, &text );
    buf = text ? WindowsGetStringRawBuffer( text, &len ) : NULL;
    if (!buf || !len)
    {
        ITextBox2 *tb2 = NULL;
        if (text) { WindowsDeleteString( text ); text = NULL; }
        if (SUCCEEDED(ITextBox_QueryInterface( tb, &IID_ITextBox2, (void **)&tb2 )) && tb2)
        {
            ITextBox2_get_PlaceholderText( tb2, &text );
            buf = text ? WindowsGetStringRawBuffer( text, &len ) : NULL;
            if (buf && len) is_placeholder = TRUE;
            ITextBox2_Release( tb2 );
        }
    }

    ITextBox_get_TextAlignment( tb, &align );
    ITextBox_get_TextWrapping( tb, &wrap );
    if (ctrl)
    {
        Thickness cpad;
        memset( &cpad, 0, sizeof(cpad) );
        IControl_get_Foreground( ctrl, &fg );
        IControl_get_FontSize( ctrl, &font_size );
        IControl_get_FontFamily( ctrl, &ff );
        IControl_get_FontWeight( ctrl, &fw );
        IControl_get_FontStyle( ctrl, &fs );
        IControl_get_Padding( ctrl, &cpad );
        if (cpad.Left > 0.0 || cpad.Top > 0.0 || cpad.Right > 0.0 || cpad.Bottom > 0.0)
            pad = cpad;
    }

    text_rc.left   = bounds.left + (FLOAT)pad.Left;
    text_rc.top    = bounds.top + (FLOAT)pad.Top;
    text_rc.right  = bounds.right - (FLOAT)pad.Right;
    text_rc.bottom = bounds.bottom - (FLOAT)pad.Bottom;

    draw_formatted_text( ctx, buf ? buf : L"", len, text_rc, fg, font_size, ff, fw, fs,
                         align, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, wrap,
                         is_placeholder ? 0.55f : 1.0f,
                         (elem == ctx->focused && !is_placeholder) ? TRUE : FALSE );

    if (fg) IBrush_Release( fg );
    if (ff) IFontFamily_Release( ff );
    if (text) WindowsDeleteString( text );
}

static void render_autosuggest_box( struct xaml_render_context *ctx, IAutoSuggestBox *asb, IControl *ctrl, D2D1_RECT_F bounds )
{
    HSTRING text = NULL;
    const WCHAR *buf = NULL;
    UINT32 len = 0;
    BOOL is_placeholder = FALSE;
    IBrush *fg = NULL;
    IFontFamily *ff = NULL;
    DOUBLE font_size = 14.0;
    FontWeight fw = { 400 };
    FontStyle fs = FontStyle_Normal;
    D2D1_ROUNDED_RECT rr;
    ID2D1SolidColorBrush *bg_br = NULL, *st_br = NULL;
    D2D1_COLOR_F bg_col = { 1.0f, 1.0f, 1.0f, 0.95f };
    D2D1_COLOR_F st_col = { 0.78f, 0.78f, 0.78f, 1.0f };
    D2D1_RECT_F text_rc;

    rr.rect = bounds;
    rr.radiusX = 4.0f;
    rr.radiusY = 4.0f;
    if (SUCCEEDED(ID2D1HwndRenderTarget_CreateSolidColorBrush( ctx->rt, &bg_col, NULL, &bg_br )) && bg_br)
    {
        ID2D1HwndRenderTarget_FillRoundedRectangle( ctx->rt, &rr, (ID2D1Brush *)bg_br );
        ID2D1SolidColorBrush_Release( bg_br );
    }
    if (SUCCEEDED(ID2D1HwndRenderTarget_CreateSolidColorBrush( ctx->rt, &st_col, NULL, &st_br )) && st_br)
    {
        ID2D1HwndRenderTarget_DrawRoundedRectangle( ctx->rt, &rr, (ID2D1Brush *)st_br, 1.0f, NULL );
        ID2D1SolidColorBrush_Release( st_br );
    }

    IAutoSuggestBox_get_Text( asb, &text );
    buf = text ? WindowsGetStringRawBuffer( text, &len ) : NULL;
    if (!buf || !len)
    {
        if (text) { WindowsDeleteString( text ); text = NULL; }
        IAutoSuggestBox_get_PlaceholderText( asb, &text );
        buf = text ? WindowsGetStringRawBuffer( text, &len ) : NULL;
        if (buf && len) is_placeholder = TRUE;
    }
    if (buf && len)
    {
        if (ctrl)
        {
            IControl_get_Foreground( ctrl, &fg );
            IControl_get_FontSize( ctrl, &font_size );
            IControl_get_FontFamily( ctrl, &ff );
            IControl_get_FontWeight( ctrl, &fw );
            IControl_get_FontStyle( ctrl, &fs );
        }
        text_rc.left = bounds.left + 12.0f;
        text_rc.top = bounds.top + 2.0f;
        text_rc.right = bounds.right - 32.0f;
        text_rc.bottom = bounds.bottom - 2.0f;
        draw_formatted_text( ctx, buf, len, text_rc, fg, font_size, ff, fw, fs,
                             TextAlignment_Left, DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
                             TextWrapping_NoWrap, is_placeholder ? 0.55f : 1.0f, FALSE );
        if (fg) IBrush_Release( fg );
        if (ff) IFontFamily_Release( ff );
    }
    if (text) WindowsDeleteString( text );

    /* Render QueryIcon on right side of AutoSuggestBox */
    {
        IAutoSuggestBox2 *asb2 = NULL;
        IIconElement *qicon = NULL;
        if (SUCCEEDED(IAutoSuggestBox_QueryInterface( asb, &IID_IAutoSuggestBox2, (void **)&asb2 )) && asb2)
        {
            IAutoSuggestBox2_get_QueryIcon( asb2, &qicon );
            IAutoSuggestBox2_Release( asb2 );
        }
        if (qicon)
        {
            D2D1_RECT_F icon_rc;
            IFontIcon *fi = NULL;
            ISymbolIcon *si = NULL;
            IPathIcon *pi = NULL;
            IBitmapIcon *bi = NULL;

            icon_rc.right = bounds.right - 6.0f;
            icon_rc.left = icon_rc.right - 24.0f;
            icon_rc.top = bounds.top + 4.0f;
            icon_rc.bottom = bounds.bottom - 4.0f;

            if (SUCCEEDED(IIconElement_QueryInterface( qicon, &IID_IFontIcon, (void **)&fi )) && fi)
            { render_font_icon( ctx, NULL, fi, icon_rc ); IFontIcon_Release( fi ); }
            else if (SUCCEEDED(IIconElement_QueryInterface( qicon, &IID_ISymbolIcon, (void **)&si )) && si)
            { render_symbol_icon( ctx, NULL, si, icon_rc ); ISymbolIcon_Release( si ); }
            else if (SUCCEEDED(IIconElement_QueryInterface( qicon, &IID_IPathIcon, (void **)&pi )) && pi)
            { render_path_icon( ctx, NULL, pi, icon_rc ); IPathIcon_Release( pi ); }
            else if (SUCCEEDED(IIconElement_QueryInterface( qicon, &IID_IBitmapIcon, (void **)&bi )) && bi)
            { render_bitmap_icon( ctx, bi, icon_rc ); IBitmapIcon_Release( bi ); }

            IIconElement_Release( qicon );
        }
    }
}

static void render_content_string( struct xaml_render_context *ctx, struct xaml_uielement *elem,
                                   IControl *ctrl, D2D1_RECT_F bounds )
{
    IContentControl *cc = NULL;
    IContentPresenter *cp = NULL;
    IInspectable *content = NULL;
    HSTRING text = NULL;
    const WCHAR *buf;
    UINT32 len = 0;

    if (!elem->obj.outer) return;

    /* If a ContentControl has an instantiated ControlTemplate (or already created a fallback UIElement child),
     * the child/ContentPresenter renders the string; do not double-draw it here. */
    if (ctrl && xaml_control_has_template_root( elem )) return;
    if (elem->children_count > 0) return;

    if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IContentControl, (void **)&cc )) && cc)
    {
        IContentControl_get_Content( cc, &content );
        IContentControl_Release( cc );
    }
    else if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IContentPresenter, (void **)&cp )) && cp)
    {
        IContentPresenter_get_Content( cp, &content );
        IContentPresenter_Release( cp );
    }

    if (!content) return;
    /* Only render non-UIElement string content here; UIElement children render via tree recursion */
    if (!xaml_uielement_from_inspectable( content ) && SUCCEEDED(xaml_unbox_string( content, &text )) && text)
    {
        buf = WindowsGetStringRawBuffer( text, &len );
        if (buf && len)
        {
            IBrush *fg = NULL;
            IFontFamily *ff = NULL;
            DOUBLE font_size = 14.0;
            FontWeight fw = { 400 };
            FontStyle fs = FontStyle_Normal;
            Thickness pad = { 0.0, 0.0, 0.0, 0.0 };
            TextAlignment halign = TextAlignment_Left;
            DWRITE_PARAGRAPH_ALIGNMENT valign = DWRITE_PARAGRAPH_ALIGNMENT_CENTER;
            D2D1_RECT_F text_rc;

            if (ctrl)
            {
                HorizontalAlignment ha = HorizontalAlignment_Center;
                VerticalAlignment va = VerticalAlignment_Center;
                Thickness cpad;
                memset( &cpad, 0, sizeof(cpad) );
                IControl_get_Foreground( ctrl, &fg );
                IControl_get_FontSize( ctrl, &font_size );
                IControl_get_FontFamily( ctrl, &ff );
                IControl_get_FontWeight( ctrl, &fw );
                IControl_get_FontStyle( ctrl, &fs );
                IControl_get_Padding( ctrl, &cpad );
                if (cpad.Left > 0.0 || cpad.Top > 0.0 || cpad.Right > 0.0 || cpad.Bottom > 0.0)
                    pad = cpad;
                else
                { pad.Left = 4.0; pad.Top = 2.0; pad.Right = 4.0; pad.Bottom = 2.0; }
                IControl_get_HorizontalContentAlignment( ctrl, &ha );
                IControl_get_VerticalContentAlignment( ctrl, &va );
                if (ha == HorizontalAlignment_Left) halign = TextAlignment_Left;
                else if (ha == HorizontalAlignment_Center) halign = TextAlignment_Center;
                else if (ha == HorizontalAlignment_Right) halign = TextAlignment_Right;
                else halign = TextAlignment_Left;
                if (va == VerticalAlignment_Top) valign = DWRITE_PARAGRAPH_ALIGNMENT_NEAR;
                else if (va == VerticalAlignment_Bottom) valign = DWRITE_PARAGRAPH_ALIGNMENT_FAR;
            }
            else if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IContentPresenter, (void **)&cp )) && cp)
            {
                IBrush *dummy_bg = NULL, *dummy_bb = NULL;
                Thickness dummy_bt, cpad;
                CornerRadius dummy_cr;
                HorizontalAlignment ha = HorizontalAlignment_Stretch;
                VerticalAlignment va = VerticalAlignment_Stretch;
                memset( &cpad, 0, sizeof(cpad) );
                IContentPresenter_get_Foreground( cp, &fg );
                IContentPresenter_get_FontSize( cp, &font_size );
                IContentPresenter_get_FontFamily( cp, &ff );
                IContentPresenter_get_FontWeight( cp, &fw );
                IContentPresenter_get_FontStyle( cp, &fs );
                IContentPresenter_Release( cp );

                if (xaml_content_presenter_get_box_chrome( elem, &dummy_bg, &dummy_bb, &dummy_bt, &dummy_cr, &cpad, &ha, &va ))
                {
                    if (dummy_bg) IBrush_Release( dummy_bg );
                    if (dummy_bb) IBrush_Release( dummy_bb );
                    pad = cpad;
                    if (ha == HorizontalAlignment_Center) halign = TextAlignment_Center;
                    else if (ha == HorizontalAlignment_Right) halign = TextAlignment_Right;
                    else halign = TextAlignment_Left;
                    if (va == VerticalAlignment_Top) valign = DWRITE_PARAGRAPH_ALIGNMENT_NEAR;
                    else if (va == VerticalAlignment_Bottom) valign = DWRITE_PARAGRAPH_ALIGNMENT_FAR;
                    else valign = DWRITE_PARAGRAPH_ALIGNMENT_CENTER;
                }
                inherit_ancestor_text_props( elem, &fg, &font_size, &ff );
            }

            text_rc.left   = bounds.left + (FLOAT)pad.Left;
            text_rc.top    = bounds.top + (FLOAT)pad.Top;
            text_rc.right  = bounds.right - (FLOAT)pad.Right;
            text_rc.bottom = bounds.bottom - (FLOAT)pad.Bottom;

            draw_formatted_text( ctx, buf, len, text_rc, fg, font_size, ff, fw, fs,
                                 halign, valign, TextWrapping_NoWrap, 1.0f, FALSE );

            if (fg) IBrush_Release( fg );
            if (ff) IFontFamily_Release( ff );
        }
        WindowsDeleteString( text );
    }
    IInspectable_Release( content );
}

static void render_image( struct xaml_render_context *ctx, IImage *img, D2D1_RECT_F bounds )
{
    IImageSource *src = NULL;
    Stretch stretch = Stretch_Uniform;
    ID2D1Bitmap *bmp = NULL;
    UINT32 pw = 0, ph = 0;
    D2D1_RECT_F dst_rc = bounds;
    FLOAT bw, bh, iw, ih;

    if (FAILED(IImage_get_Source( img, &src )) || !src) return;
    IImage_get_Stretch( img, &stretch );

    if (!get_or_upload_source_bitmap( ctx->state, ctx->rt, src, &bmp, &pw, &ph ) || !bmp || !pw || !ph)
    {
        IImageSource_Release( src );
        return;
    }
    IImageSource_Release( src );

    bw = bounds.right - bounds.left;
    bh = bounds.bottom - bounds.top;
    iw = (FLOAT)pw;
    ih = (FLOAT)ph;

    if (bw > 0.0f && bh > 0.0f && iw > 0.0f && ih > 0.0f)
    {
        if (stretch == Stretch_None)
        {
            dst_rc.left = bounds.left;
            dst_rc.top = bounds.top;
            dst_rc.right = bounds.left + iw;
            dst_rc.bottom = bounds.top + ih;
        }
        else if (stretch == Stretch_Uniform || stretch == Stretch_UniformToFill)
        {
            FLOAT sx = bw / iw;
            FLOAT sy = bh / ih;
            FLOAT sc = (stretch == Stretch_Uniform) ? (sx < sy ? sx : sy) : (sx > sy ? sx : sy);
            FLOAT dw = iw * sc;
            FLOAT dh = ih * sc;
            dst_rc.left = bounds.left + (bw - dw) * 0.5f;
            dst_rc.top = bounds.top + (bh - dh) * 0.5f;
            dst_rc.right = dst_rc.left + dw;
            dst_rc.bottom = dst_rc.top + dh;
        }
    }

    ID2D1HwndRenderTarget_PushAxisAlignedClip( ctx->rt, &bounds, D2D1_ANTIALIAS_MODE_ALIASED );
    ID2D1HwndRenderTarget_DrawBitmap( ctx->rt, bmp, &dst_rc, ctx->effective_opacity,
                                      D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, NULL );
    ID2D1HwndRenderTarget_PopAxisAlignedClip( ctx->rt );
}

static void render_composition_visual( struct xaml_render_context *ctx, IVisual *vis,
                                       D2D1_RECT_F parent_bounds, int depth )
{
    boolean visible = TRUE;
    FLOAT vop = 1.0f;
    FLOAT prev_opacity;
    FLOAT parent_w, parent_h, eff_w, eff_h;
    Vector3 off = { 0.0f, 0.0f, 0.0f };
    Vector3 rel_off = { 0.0f, 0.0f, 0.0f };
    Vector2 sz = { 0.0f, 0.0f };
    Vector2 rel_sz = { 0.0f, 0.0f };
    Vector2 anchor = { 0.0f, 0.0f };
    Vector3 center = { 0.0f, 0.0f, 0.0f };
    Vector3 scale = { 1.0f, 1.0f, 1.0f };
    Vector3 rot_axis = { 0.0f, 0.0f, 1.0f };
    Quaternion orient = { 0.0f, 0.0f, 0.0f, 1.0f };
    FLOAT rot_rad = 0.0f;
    Matrix4x4 tm;
    D2D1_MATRIX_3X2_F prev_m, local_m, next_m;
    D2D1_RECT_F vbounds;
    IVisual2 *vis2 = NULL;
    ICompositionClip *vclip = NULL;
    BOOL pushed_clip = FALSE;
    ISpriteVisual *sv = NULL;
    IContainerVisual *cv = NULL;

    if (!ctx || !ctx->rt || !vis || depth > 32) return;

    memset( &tm, 0, sizeof(tm) );
    tm.M11 = 1.0f; tm.M22 = 1.0f; tm.M33 = 1.0f; tm.M44 = 1.0f;

    IVisual_get_IsVisible( vis, &visible );
    IVisual_get_Opacity( vis, &vop );
    if (!visible) return;
    if (vop <= 0.001f) return;

    IVisual_get_Offset( vis, &off );
    IVisual_get_Size( vis, &sz );
    IVisual_get_AnchorPoint( vis, &anchor );
    IVisual_get_CenterPoint( vis, &center );
    IVisual_get_Scale( vis, &scale );
    IVisual_get_RotationAngle( vis, &rot_rad );
    IVisual_get_RotationAxis( vis, &rot_axis );
    IVisual_get_Orientation( vis, &orient );
    IVisual_get_TransformMatrix( vis, &tm );

    if (SUCCEEDED(IVisual_QueryInterface( vis, &IID_IVisual2, (void **)&vis2 )) && vis2)
    {
        IVisual2_get_RelativeOffsetAdjustment( vis2, &rel_off );
        IVisual2_get_RelativeSizeAdjustment( vis2, &rel_sz );
        IVisual2_Release( vis2 );
    }

    parent_w = parent_bounds.right - parent_bounds.left;
    parent_h = parent_bounds.bottom - parent_bounds.top;
    eff_w = sz.X + rel_sz.X * parent_w;
    eff_h = sz.Y + rel_sz.Y * parent_h;

    /* Compute 2D local-to-parent transform following Windows.UI.Composition order:
     * T(-anchor * size) -> TransformMatrix -> T(-center) * S(scale) * R(rot) * T(+center) -> T(offset + rel_offset * parent_size)
     */
    local_m = d2d_matrix_identity();

    if (anchor.X != 0.0f || anchor.Y != 0.0f)
    {
        D2D1_MATRIX_3X2_F t = d2d_matrix_identity();
        t._31 = -anchor.X * eff_w;
        t._32 = -anchor.Y * eff_h;
        local_m = d2d_matrix_multiply( &local_m, &t );
    }

    if (tm.M11 != 1.0f || tm.M12 != 0.0f || tm.M21 != 0.0f || tm.M22 != 1.0f ||
        tm.M41 != 0.0f || tm.M42 != 0.0f)
    {
        D2D1_MATRIX_3X2_F tm2;
        tm2._11 = tm.M11; tm2._12 = tm.M12;
        tm2._21 = tm.M21; tm2._22 = tm.M22;
        tm2._31 = tm.M41; tm2._32 = tm.M42;
        local_m = d2d_matrix_multiply( &local_m, &tm2 );
    }

    {
        FLOAT eff_rot = (rot_axis.Z < 0.0f) ? -rot_rad : rot_rad;
        if (fabsf( orient.Z ) > 1e-5f)
            eff_rot += 2.0f * atan2f( orient.Z, orient.W );

        if (scale.X != 1.0f || scale.Y != 1.0f || fabsf( eff_rot ) > 1e-6f)
        {
            D2D1_MATRIX_3X2_F t;
            if (center.X != 0.0f || center.Y != 0.0f)
            {
                t = d2d_matrix_identity();
                t._31 = -center.X;
                t._32 = -center.Y;
                local_m = d2d_matrix_multiply( &local_m, &t );
            }
            if (scale.X != 1.0f || scale.Y != 1.0f)
            {
                t = d2d_matrix_identity();
                t._11 = scale.X;
                t._22 = scale.Y;
                local_m = d2d_matrix_multiply( &local_m, &t );
            }
            if (fabsf( eff_rot ) > 1e-6f)
            {
                FLOAT c = cosf( eff_rot ), s = sinf( eff_rot );
                t._11 = c;  t._12 = s;
                t._21 = -s; t._22 = c;
                t._31 = 0.0f; t._32 = 0.0f;
                local_m = d2d_matrix_multiply( &local_m, &t );
            }
            if (center.X != 0.0f || center.Y != 0.0f)
            {
                t = d2d_matrix_identity();
                t._31 = center.X;
                t._32 = center.Y;
                local_m = d2d_matrix_multiply( &local_m, &t );
            }
        }
    }

    {
        FLOAT tx = off.X + rel_off.X * parent_w;
        FLOAT ty = off.Y + rel_off.Y * parent_h;
        if (tx != 0.0f || ty != 0.0f)
        {
            D2D1_MATRIX_3X2_F t = d2d_matrix_identity();
            t._31 = tx;
            t._32 = ty;
            local_m = d2d_matrix_multiply( &local_m, &t );
        }
    }

    ID2D1HwndRenderTarget_GetTransform( ctx->rt, &prev_m );
    next_m = d2d_matrix_multiply( &local_m, &prev_m );
    ID2D1HwndRenderTarget_SetTransform( ctx->rt, &next_m );

    vbounds.left = 0.0f;
    vbounds.top = 0.0f;
    vbounds.right = (eff_w > 0.0f) ? eff_w : parent_w;
    vbounds.bottom = (eff_h > 0.0f) ? eff_h : parent_h;

    if (SUCCEEDED(IVisual_get_Clip( vis, &vclip )) && vclip)
    {
        IInsetClip *iclip = NULL;
        IRectangleClip *rclip = NULL;
        D2D1_RECT_F d2d_cr = { 0.0f, 0.0f, 0.0f, 0.0f };
        BOOL have_clip = FALSE;
        if (SUCCEEDED(IInspectable_QueryInterface( (IInspectable *)vclip, &IID_IInsetClip, (void **)&iclip )) && iclip)
        {
            FLOAT li = 0.0f, ti = 0.0f, ri = 0.0f, bi = 0.0f;
            IInsetClip_get_LeftInset( iclip, &li );
            IInsetClip_get_TopInset( iclip, &ti );
            IInsetClip_get_RightInset( iclip, &ri );
            IInsetClip_get_BottomInset( iclip, &bi );
            d2d_cr.left = li; d2d_cr.top = ti;
            d2d_cr.right = vbounds.right - ri;
            d2d_cr.bottom = vbounds.bottom - bi;
            have_clip = TRUE;
            IInsetClip_Release( iclip );
        }
        else if (SUCCEEDED(IInspectable_QueryInterface( (IInspectable *)vclip, &IID_IRectangleClip, (void **)&rclip )) && rclip)
        {
            FLOAT cl = 0.0f, ct = 0.0f, cr = vbounds.right, cb = vbounds.bottom;
            IRectangleClip_get_Left( rclip, &cl );
            IRectangleClip_get_Top( rclip, &ct );
            IRectangleClip_get_Right( rclip, &cr );
            IRectangleClip_get_Bottom( rclip, &cb );
            d2d_cr.left = cl; d2d_cr.top = ct; d2d_cr.right = cr; d2d_cr.bottom = cb;
            have_clip = TRUE;
            IRectangleClip_Release( rclip );
        }
        ICompositionClip_Release( vclip );
        if (have_clip)
        {
            if (d2d_cr.right <= d2d_cr.left || d2d_cr.bottom <= d2d_cr.top)
            {
                ID2D1HwndRenderTarget_SetTransform( ctx->rt, &prev_m );
                return;
            }
            ID2D1HwndRenderTarget_PushAxisAlignedClip( ctx->rt, &d2d_cr, D2D1_ANTIALIAS_MODE_ALIASED );
            pushed_clip = TRUE;
        }
    }

    prev_opacity = ctx->effective_opacity;
    ctx->effective_opacity *= vop;

    if (vbounds.right > 0.0f && vbounds.bottom > 0.0f)
    {
        if (SUCCEEDED(IVisual_QueryInterface( vis, &IID_ISpriteVisual, (void **)&sv )) && sv)
        {
            ICompositionBrush *cb = NULL;
            if (SUCCEEDED(ISpriteVisual_get_Brush( sv, &cb )) && cb)
            {
                ID2D1Brush *d2d_b = create_d2d_brush_from_composition_brush(
                    ctx->state, ctx->rt, cb, vbounds, ctx->effective_opacity );
                if (d2d_b)
                {
                    ID2D1HwndRenderTarget_FillRectangle( ctx->rt, &vbounds, d2d_b );
                    ID2D1Brush_Release( d2d_b );
                }
                ICompositionBrush_Release( cb );
            }
            ISpriteVisual_Release( sv );
        }
    }

    if (SUCCEEDED(IVisual_QueryInterface( vis, &IID_IContainerVisual, (void **)&cv )) && cv)
    {
        IVisualCollection *vc = NULL;
        if (SUCCEEDED(IContainerVisual_get_Children( cv, &vc )) && vc)
        {
            IIterable_Visual *iter_able = NULL;
            if (SUCCEEDED(IVisualCollection_QueryInterface( vc, &IID_IIterable_Visual, (void **)&iter_able )) && iter_able)
            {
                IIterator_Visual *it = NULL;
                if (SUCCEEDED(IIterable_Visual_First( iter_able, &it )) && it)
                {
                    boolean has = FALSE;
                    while (SUCCEEDED(IIterator_Visual_get_HasCurrent( it, &has )) && has)
                    {
                        IVisual *child = NULL;
                        if (SUCCEEDED(IIterator_Visual_get_Current( it, &child )) && child)
                        {
                            render_composition_visual( ctx, child, vbounds, depth + 1 );
                            IVisual_Release( child );
                        }
                        if (FAILED(IIterator_Visual_MoveNext( it, &has )) || !has) break;
                    }
                    IIterator_Visual_Release( it );
                }
                IIterable_Visual_Release( iter_able );
            }
            IVisualCollection_Release( vc );
        }
        IContainerVisual_Release( cv );
    }

    ctx->effective_opacity = prev_opacity;
    if (pushed_clip)
        ID2D1HwndRenderTarget_PopAxisAlignedClip( ctx->rt );
    ID2D1HwndRenderTarget_SetTransform( ctx->rt, &prev_m );
}

/* ============================================================================
 * Recursive Visual Tree Paint Traversal
 * ============================================================================ */
static void upload_and_draw_swapchain_pixels( struct xaml_render_context *ctx,
                                              const BYTE *src_ptr, UINT32 src_pitch,
                                              UINT32 width, UINT32 height, DXGI_FORMAT fmt,
                                              D2D1_RECT_F bounds )
{
    struct xaml_window_render_state *st = ctx->state;
    BOOL is_rgba = (fmt == DXGI_FORMAT_R8G8B8A8_UNORM || fmt == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB);

    if (!st->sc_bitmap || st->sc_bitmap_w != width || st->sc_bitmap_h != height)
    {
        D2D1_SIZE_U bsz = { width, height };
        D2D1_BITMAP_PROPERTIES bp;
        if (st->sc_bitmap) { ID2D1Bitmap_Release( st->sc_bitmap ); st->sc_bitmap = NULL; }
        bp.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
        bp.pixelFormat.alphaMode = D2D1_ALPHA_MODE_IGNORE;
        bp.dpiX = 96.0f;
        bp.dpiY = 96.0f;
        if (SUCCEEDED(ID2D1HwndRenderTarget_CreateBitmap( ctx->rt, bsz, NULL, 0, &bp, &st->sc_bitmap )) && st->sc_bitmap)
        {
            st->sc_bitmap_w = width;
            st->sc_bitmap_h = height;
        }
    }

    if (st->sc_bitmap && src_ptr)
    {
        if (is_rgba)
        {
            UINT32 row_bytes = width * 4;
            UINT32 need = row_bytes * height;
            if (need > st->sc_swizzle_cap)
            {
                BYTE *nb = realloc( st->sc_swizzle_buf, need );
                if (nb) { st->sc_swizzle_buf = nb; st->sc_swizzle_cap = need; }
            }
            if (st->sc_swizzle_buf && st->sc_swizzle_cap >= need)
            {
                UINT32 y, x;
                for (y = 0; y < height; y++)
                {
                    const BYTE *srow = src_ptr + y * src_pitch;
                    BYTE *drow = st->sc_swizzle_buf + y * row_bytes;
                    for (x = 0; x < width; x++)
                    {
                        drow[x * 4 + 0] = srow[x * 4 + 2];
                        drow[x * 4 + 1] = srow[x * 4 + 1];
                        drow[x * 4 + 2] = srow[x * 4 + 0];
                        drow[x * 4 + 3] = 0xFF;
                    }
                }
                src_ptr = st->sc_swizzle_buf;
                src_pitch = row_bytes;
            }
        }
        ID2D1Bitmap_CopyFromMemory( st->sc_bitmap, NULL, src_ptr, src_pitch );
        ID2D1HwndRenderTarget_DrawBitmap( ctx->rt, st->sc_bitmap, &bounds,
                                          ctx->effective_opacity,
                                          D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, NULL );
    }
}

static void render_swapchain_background( struct xaml_render_context *ctx, IUnknown *sc_unk, D2D1_RECT_F bounds )
{
    IDXGIVkPresentedFrameLocal *pf = NULL;
    IDXGISwapChain *sc = NULL;
    ID3D11Texture2D *bb = NULL;
    ID3D11Device *dev = NULL;
    ID3D11DeviceContext *dctx = NULL;
    ID3D10MultithreadLocal *mt = NULL;
    D3D11_TEXTURE2D_DESC desc;
    D3D11_MAPPED_SUBRESOURCE mapped;
    struct xaml_window_render_state *st;

    if (!ctx || !ctx->rt || !ctx->state || !sc_unk) return;
    st = ctx->state;

    if (st->sc_last_swapchain != sc_unk)
    {
        st->sc_last_swapchain = sc_unk;
        st->sc_last_frame_id = 0;
    }

    /* Fast, thread-safe, Present()-synchronized path via DXVK IDXGIVkPresentedFrame.
     * Avoids touching the application's ID3D11DeviceContext from the XAML UI thread
     * (preventing unsynchronized context data races) and reads only completed frames
     * (preventing mid-frame flicker of 2D overlays drawn after 3D rendering). */
    if (SUCCEEDED(IUnknown_QueryInterface( sc_unk, &local_IID_IDXGIVkPresentedFrame, (void **)&pf )) && pf)
    {
        UINT w = 0, h = 0, pitch = 0;
        DXGI_FORMAT fmt = DXGI_FORMAT_UNKNOWN;
        const void *data = NULL;
        UINT64 frame_id = 0;
        HRESULT hr = pf->lpVtbl->AcquirePresentedFrame( pf, &w, &h, &fmt, &pitch, &data, &frame_id );
        if (hr == S_OK && data && w > 0 && h > 0)
        {
            if (frame_id != st->sc_last_frame_id || !st->sc_bitmap ||
                st->sc_bitmap_w != w || st->sc_bitmap_h != h)
            {
                upload_and_draw_swapchain_pixels( ctx, (const BYTE *)data, pitch, w, h, fmt, bounds );
                st->sc_last_frame_id = frame_id;
            }
            else if (st->sc_bitmap)
            {
                ID2D1HwndRenderTarget_DrawBitmap( ctx->rt, st->sc_bitmap, &bounds,
                                                  ctx->effective_opacity,
                                                  D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, NULL );
            }
            pf->lpVtbl->ReleasePresentedFrame( pf );
        }
        else if (st->sc_bitmap)
        {
            ID2D1HwndRenderTarget_DrawBitmap( ctx->rt, st->sc_bitmap, &bounds,
                                              ctx->effective_opacity,
                                              D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, NULL );
        }
        pf->lpVtbl->Release( pf );
        return;
    }

    /* Fallback path for non-DXVK D3D11 backends: synchronize via ID3D10Multithread */
    if (FAILED(IUnknown_QueryInterface( sc_unk, &local_IID_IDXGISwapChain, (void **)&sc )) || !sc) return;

    if (SUCCEEDED(IDXGISwapChain_GetBuffer( sc, 0, &local_IID_ID3D11Texture2D, (void **)&bb )) && bb)
    {
        ID3D11Texture2D_GetDesc( bb, &desc );
        ID3D11Texture2D_GetDevice( bb, &dev );
        if (dev && desc.Width > 0 && desc.Height > 0)
        {
            if (SUCCEEDED(ID3D11Device_QueryInterface( dev, &local_IID_ID3D10Multithread, (void **)&mt )) && mt)
            {
                mt->lpVtbl->SetMultithreadProtected( mt, TRUE );
                mt->lpVtbl->Enter( mt );
            }
            ID3D11Device_GetImmediateContext( dev, &dctx );
            if (dctx)
            {
                if (!st->sc_staging || st->sc_staging_dev != dev ||
                    st->sc_staging_w != desc.Width || st->sc_staging_h != desc.Height ||
                    st->sc_staging_fmt != desc.Format)
                {
                    D3D11_TEXTURE2D_DESC sdesc = desc;
                    if (st->sc_staging) { ID3D11Texture2D_Release( st->sc_staging ); st->sc_staging = NULL; }
                    if (st->sc_staging_dev) { ID3D11Device_Release( st->sc_staging_dev ); st->sc_staging_dev = NULL; }
                    sdesc.MipLevels = 1;
                    sdesc.ArraySize = 1;
                    sdesc.SampleDesc.Count = 1;
                    sdesc.SampleDesc.Quality = 0;
                    sdesc.Usage = D3D11_USAGE_STAGING;
                    sdesc.BindFlags = 0;
                    sdesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                    sdesc.MiscFlags = 0;
                    if (SUCCEEDED(ID3D11Device_CreateTexture2D( dev, &sdesc, NULL, &st->sc_staging )) && st->sc_staging)
                    {
                        st->sc_staging_dev = dev;
                        ID3D11Device_AddRef( dev );
                        st->sc_staging_w = desc.Width;
                        st->sc_staging_h = desc.Height;
                        st->sc_staging_fmt = desc.Format;
                    }
                }

                if (st->sc_staging)
                {
                    ID3D11DeviceContext_CopyResource( dctx, (ID3D11Resource *)st->sc_staging, (ID3D11Resource *)bb );
                    if (SUCCEEDED(ID3D11DeviceContext_Map( dctx, (ID3D11Resource *)st->sc_staging, 0, D3D11_MAP_READ, 0, &mapped )))
                    {
                        upload_and_draw_swapchain_pixels( ctx, (const BYTE *)mapped.pData, mapped.RowPitch,
                                                          desc.Width, desc.Height, desc.Format, bounds );
                        ID3D11DeviceContext_Unmap( dctx, (ID3D11Resource *)st->sc_staging, 0 );
                    }
                }
                ID3D11DeviceContext_Release( dctx );
            }
            if (mt)
            {
                mt->lpVtbl->Leave( mt );
                mt->lpVtbl->Release( mt );
            }
            ID3D11Device_Release( dev );
        }
        ID3D11Texture2D_Release( bb );
    }
    IDXGISwapChain_Release( sc );
}

static void render_element_recursive( struct xaml_render_context *ctx, struct xaml_uielement *elem, UINT32 depth )
{
    D2D1_MATRIX_3X2_F prev_xform, local_xform, combined_xform;
    FLOAT mat[6];
    FLOAT w, h;
    D2D1_RECT_F bounds;
    BOOL pushed_clip = FALSE;
    BOOL pushed_scroll_clip = FALSE;
    FLOAT prev_opacity;
    IInspectable *outer;
    const struct xaml_vtable_hooks *hooks;
    struct xaml_uielement *children[64];
    UINT32 child_count, i;

    if (!elem || depth >= XAML_MAX_RENDER_DEPTH) return;
    if (ctx->perf) ctx->perf_nodes_visited++;
    if (elem->obj.class_id == XAML_CLASS_POPUP || elem->obj.class_id == XAML_CLASS_TOOL_TIP) return;
    if (elem->visibility == Visibility_Collapsed) return;
    {
        DOUBLE elem_opacity = elem->opacity;
        if (elem->visual)
        {
            FLOAT vop = 1.0f;
            if (SUCCEEDED(__x_ABI_CWindows_CUI_CComposition_CIVisual_get_Opacity( elem->visual, &vop )))
            {
                if (elem->has_opacity_animation)
                    elem_opacity = (DOUBLE)vop;
                else if (vop < 0.999f)
                    elem_opacity *= (DOUBLE)vop;
            }
        }
        if (elem_opacity <= 0.0) return;
        prev_opacity = (FLOAT)elem_opacity;
    }

    /* WinUI TeachingTip (ContentControl subclass) renders in its own Popup when opened, never inline */
    if (elem->obj.class_id == XAML_CLASS_CONTENT_CONTROL && elem->obj.outer &&
        elem->obj.outer != &elem->obj.inner_inspectable)
    {
        HSTRING hcls = NULL;
        if (SUCCEEDED(IInspectable_GetRuntimeClassName( elem->obj.outer, &hcls )) && hcls)
        {
            const WCHAR *cname = WindowsGetStringRawBuffer( hcls, NULL );
            BOOL skip_overlay = cname &&
                (!wcscmp( cname, L"Microsoft.UI.Xaml.Controls.TeachingTip" ) ||
                 !wcscmp( cname, L"Windows.UI.Xaml.Controls.ToolTip" ));
            WindowsDeleteString( hcls );
            if (skip_overlay) return;
        }
    }

    w = elem->final_rect.Width > 0.0f ? elem->final_rect.Width : elem->render_size.Width;
    h = elem->final_rect.Height > 0.0f ? elem->final_rect.Height : elem->render_size.Height;
    bounds.left = 0.0f;
    bounds.top = 0.0f;
    bounds.right = w;
    bounds.bottom = h;

    /* Push element transform (final_rect offset + RenderTransform) */
    ID2D1HwndRenderTarget_GetTransform( ctx->rt, &prev_xform );
    xaml_transform_compute_matrix( elem, mat );
    local_xform._11 = mat[0]; local_xform._12 = mat[1];
    local_xform._21 = mat[2]; local_xform._22 = mat[3];
    local_xform._31 = mat[4]; local_xform._32 = mat[5];
    combined_xform = d2d_matrix_multiply( &local_xform, &prev_xform );
    ID2D1HwndRenderTarget_SetTransform( ctx->rt, &combined_xform );

    {
        D2D1_RECT_F saved_world_clip = ctx->world_clip;
        BOOL axis_aligned = (fabsf( combined_xform._12 ) < 1e-4f && fabsf( combined_xform._21 ) < 1e-4f &&
                             combined_xform._11 > 0.0f && combined_xform._22 > 0.0f);
        BOOL self_visible = TRUE;

        if (axis_aligned && w > 0.0f && h > 0.0f)
        {
            FLOAT wx0 = combined_xform._31;
            FLOAT wy0 = combined_xform._32;
            FLOAT wx1 = combined_xform._31 + w * combined_xform._11;
            FLOAT wy1 = combined_xform._32 + h * combined_xform._22;
            if (wx1 <= ctx->world_clip.left || wx0 >= ctx->world_clip.right ||
                wy1 <= ctx->world_clip.top || wy0 >= ctx->world_clip.bottom)
                self_visible = FALSE;
        }

        /* Apply Clip (UIElement.Clip IRectangleGeometry or Composition IVisual.Clip IInsetClip/IRectangleClip) */
        if (elem->clip)
        {
            IRectangleGeometry *rg = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( elem->clip, &IID_IRectangleGeometry, (void **)&rg )) && rg)
            {
                Rect cr;
                if (SUCCEEDED(IRectangleGeometry_get_Rect( rg, &cr )))
                {
                    D2D1_RECT_F d2d_cr = { cr.X, cr.Y, cr.X + cr.Width, cr.Y + cr.Height };
                    if (d2d_cr.right <= d2d_cr.left || d2d_cr.bottom <= d2d_cr.top)
                    {
                        IRectangleGeometry_Release( rg );
                        ID2D1HwndRenderTarget_SetTransform( ctx->rt, &prev_xform );
                        return;
                    }
                    if (axis_aligned)
                    {
                        FLOAT cx0 = combined_xform._31 + d2d_cr.left * combined_xform._11;
                        FLOAT cy0 = combined_xform._32 + d2d_cr.top * combined_xform._22;
                        FLOAT cx1 = combined_xform._31 + d2d_cr.right * combined_xform._11;
                        FLOAT cy1 = combined_xform._32 + d2d_cr.bottom * combined_xform._22;
                        if (cx0 > ctx->world_clip.left) ctx->world_clip.left = cx0;
                        if (cy0 > ctx->world_clip.top) ctx->world_clip.top = cy0;
                        if (cx1 < ctx->world_clip.right) ctx->world_clip.right = cx1;
                        if (cy1 < ctx->world_clip.bottom) ctx->world_clip.bottom = cy1;
                        if (ctx->world_clip.right <= ctx->world_clip.left || ctx->world_clip.bottom <= ctx->world_clip.top)
                        {
                            IRectangleGeometry_Release( rg );
                            ctx->world_clip = saved_world_clip;
                            ID2D1HwndRenderTarget_SetTransform( ctx->rt, &prev_xform );
                            return;
                        }
                    }
                    ID2D1HwndRenderTarget_PushAxisAlignedClip( ctx->rt, &d2d_cr, D2D1_ANTIALIAS_MODE_ALIASED );
                    pushed_clip = TRUE;
                }
                IRectangleGeometry_Release( rg );
            }
        }
        if (!pushed_clip && elem->visual && w > 0.0f && h > 0.0f)
        {
            __x_ABI_CWindows_CUI_CComposition_CICompositionClip *vclip = NULL;
            if (SUCCEEDED(__x_ABI_CWindows_CUI_CComposition_CIVisual_get_Clip( elem->visual, &vclip )) && vclip)
            {
                __x_ABI_CWindows_CUI_CComposition_CIInsetClip *iclip = NULL;
                __x_ABI_CWindows_CUI_CComposition_CIRectangleClip *rclip = NULL;
                D2D1_RECT_F d2d_cr = { 0, 0, 0, 0 };
                BOOL have_vclip = FALSE;
                if (SUCCEEDED(IInspectable_QueryInterface( (IInspectable *)vclip, &IID___x_ABI_CWindows_CUI_CComposition_CIInsetClip, (void **)&iclip )) && iclip)
                {
                    FLOAT li = 0.0f, ti = 0.0f, ri = 0.0f, bi = 0.0f;
                    __x_ABI_CWindows_CUI_CComposition_CIInsetClip_get_LeftInset( iclip, &li );
                    __x_ABI_CWindows_CUI_CComposition_CIInsetClip_get_TopInset( iclip, &ti );
                    __x_ABI_CWindows_CUI_CComposition_CIInsetClip_get_RightInset( iclip, &ri );
                    __x_ABI_CWindows_CUI_CComposition_CIInsetClip_get_BottomInset( iclip, &bi );
                    d2d_cr.left = li; d2d_cr.top = ti; d2d_cr.right = w - ri; d2d_cr.bottom = h - bi;
                    have_vclip = TRUE;
                    __x_ABI_CWindows_CUI_CComposition_CIInsetClip_Release( iclip );
                }
                else if (SUCCEEDED(IInspectable_QueryInterface( (IInspectable *)vclip, &IID___x_ABI_CWindows_CUI_CComposition_CIRectangleClip, (void **)&rclip )) && rclip)
                {
                    FLOAT cl = 0.0f, ct = 0.0f, cr = w, cb = h;
                    __x_ABI_CWindows_CUI_CComposition_CIRectangleClip_get_Left( rclip, &cl );
                    __x_ABI_CWindows_CUI_CComposition_CIRectangleClip_get_Top( rclip, &ct );
                    __x_ABI_CWindows_CUI_CComposition_CIRectangleClip_get_Right( rclip, &cr );
                    __x_ABI_CWindows_CUI_CComposition_CIRectangleClip_get_Bottom( rclip, &cb );
                    d2d_cr.left = cl; d2d_cr.top = ct; d2d_cr.right = cr; d2d_cr.bottom = cb;
                    have_vclip = TRUE;
                    __x_ABI_CWindows_CUI_CComposition_CIRectangleClip_Release( rclip );
                }
                __x_ABI_CWindows_CUI_CComposition_CICompositionClip_Release( vclip );
                if (have_vclip)
                {
                    if (d2d_cr.right <= d2d_cr.left || d2d_cr.bottom <= d2d_cr.top)
                    {
                        ctx->world_clip = saved_world_clip;
                        ID2D1HwndRenderTarget_SetTransform( ctx->rt, &prev_xform );
                        return;
                    }
                    if (axis_aligned)
                    {
                        FLOAT cx0 = combined_xform._31 + d2d_cr.left * combined_xform._11;
                        FLOAT cy0 = combined_xform._32 + d2d_cr.top * combined_xform._22;
                        FLOAT cx1 = combined_xform._31 + d2d_cr.right * combined_xform._11;
                        FLOAT cy1 = combined_xform._32 + d2d_cr.bottom * combined_xform._22;
                        if (cx0 > ctx->world_clip.left) ctx->world_clip.left = cx0;
                        if (cy0 > ctx->world_clip.top) ctx->world_clip.top = cy0;
                        if (cx1 < ctx->world_clip.right) ctx->world_clip.right = cx1;
                        if (cy1 < ctx->world_clip.bottom) ctx->world_clip.bottom = cy1;
                        if (ctx->world_clip.right <= ctx->world_clip.left || ctx->world_clip.bottom <= ctx->world_clip.top)
                        {
                            ctx->world_clip = saved_world_clip;
                            ID2D1HwndRenderTarget_SetTransform( ctx->rt, &prev_xform );
                            return;
                        }
                    }
                    ID2D1HwndRenderTarget_PushAxisAlignedClip( ctx->rt, &d2d_cr, D2D1_ANTIALIAS_MODE_ALIASED );
                    pushed_clip = TRUE;
                }
            }
        }

    /* Apply Opacity via effective_opacity multiplier (avoids stubbed D2D1 PushLayer overhead) */
    {
        FLOAT elem_op_val = prev_opacity;
        prev_opacity = ctx->effective_opacity;
        if (elem_op_val < 0.999f)
            ctx->effective_opacity *= elem_op_val;
    }
    {
    BOOL prev_dark = ctx->is_dark_theme;
    if (elem->obj.is_frameworkelement)
    {
        struct xaml_frameworkelement *tfe = CONTAINING_RECORD( elem, struct xaml_frameworkelement, ui );
        if (tfe->requested_theme == ElementTheme_Dark) ctx->is_dark_theme = TRUE;
        else if (tfe->requested_theme == ElementTheme_Light) ctx->is_dark_theme = FALSE;
    }

    outer = elem->obj.outer;
    {
        ITextBox *post_tbox = NULL;
        IAutoSuggestBox *post_asb = NULL;
        IControl *post_ctrl = NULL;
        BOOL has_template = elem->obj.is_control ? xaml_control_has_template_root( elem ) : FALSE;
        enum xaml_class_id cid = elem->obj.class_id;

        if (self_visible && outer && w > 0.0f && h > 0.0f)
        {
            IBorder *border = NULL;
            IPanel *panel = NULL;
            IControl *ctrl = NULL;
            IShape *shape = NULL;
            ITextBlock *tblock = NULL;
            ITextBox *tbox = NULL;
            IAutoSuggestBox *asb = NULL;
            IImage *img = NULL;
            IFontIcon *ficon = NULL;
            ISymbolIcon *sicon = NULL;
            IPathIcon *picon = NULL;
            IBitmapIcon *bicon = NULL;
            BOOL is_panel_cls = (cid == XAML_CLASS_PANEL || cid == XAML_CLASS_GRID ||
                                 cid == XAML_CLASS_STACK_PANEL || cid == XAML_CLASS_CANVAS ||
                                 cid == XAML_CLASS_RELATIVE_PANEL || cid == XAML_CLASS_ITEMS_STACK_PANEL ||
                                 cid == XAML_CLASS_ITEMS_WRAP_GRID || cid == XAML_CLASS_VIRTUALIZING_STACK_PANEL ||
                                 cid == XAML_CLASS_SWAP_CHAIN_BACKGROUND_PANEL);
            BOOL is_cp_cls = (cid == XAML_CLASS_CONTENT_PRESENTER || cid == XAML_CLASS_SCROLL_CONTENT_PRESENTER ||
                              cid == XAML_CLASS_LIST_VIEW_ITEM_PRESENTER);

            if (ctx->perf) ctx->perf_nodes_visible++;

            if (cid == XAML_CLASS_BORDER &&
                SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IBorder, (void **)&border )) && border)
            {
                render_border( ctx, border, bounds );
                IBorder_Release( border );
            }
            else if (is_panel_cls &&
                     SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IPanel, (void **)&panel )) && panel)
            {
                if (cid == XAML_CLASS_SWAP_CHAIN_BACKGROUND_PANEL)
                {
                    IUnknown *sc = xaml_swapchain_bg_panel_get_swapchain( elem );
                    if (sc) render_swapchain_background( ctx, sc, bounds );
                }
                render_panel( ctx, elem, panel, bounds );
                IPanel_Release( panel );
            }
            if (is_cp_cls)
                render_content_presenter_chrome( ctx, elem, bounds );
            if (elem->obj.is_control && SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IControl, (void **)&ctrl )) && ctrl)
            {
                if (!has_template)
                    render_control_chrome( ctx, elem, ctrl, bounds );
            }
            if (cid >= XAML_CLASS_SHAPES_BASE && cid < XAML_CLASS_ANIMATION_BASE &&
                SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IShape, (void **)&shape )) && shape)
            {
                render_shape( ctx, elem, shape, bounds );
                IShape_Release( shape );
            }
            else if (cid == XAML_CLASS_TEXT_BLOCK &&
                     SUCCEEDED(IInspectable_QueryInterface( outer, &IID_ITextBlock, (void **)&tblock )) && tblock)
            {
                render_textblock( ctx, elem, tblock, bounds );
                ITextBlock_Release( tblock );
            }
            else if (cid == XAML_CLASS_RICH_TEXT_BLOCK)
            {
                IRichTextBlock *rtb = NULL;
                if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IRichTextBlock, (void **)&rtb )) && rtb)
                {
                    render_richtextblock( ctx, elem, rtb, bounds );
                    IRichTextBlock_Release( rtb );
                }
            }
            else if (cid == XAML_CLASS_TEXT_BOX &&
                     SUCCEEDED(IInspectable_QueryInterface( outer, &IID_ITextBox, (void **)&tbox )) && tbox)
            {
                if (has_template)
                {
                    /* Draw TextBox text AFTER template children so BorderElement background doesn't overwrite it */
                    post_tbox = tbox;
                    if (ctrl) { post_ctrl = ctrl; IControl_AddRef( post_ctrl ); }
                }
                else
                {
                    render_textbox_text( ctx, elem, tbox, ctrl, bounds );
                    ITextBox_Release( tbox );
                }
            }
            else if (cid == XAML_CLASS_AUTO_SUGGEST_BOX &&
                     SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IAutoSuggestBox, (void **)&asb )) && asb)
            {
                if (!has_template)
                {
                    render_autosuggest_box( ctx, asb, ctrl, bounds );
                    IAutoSuggestBox_Release( asb );
                }
                else
                {
                    post_asb = asb;
                    if (ctrl) { post_ctrl = ctrl; IControl_AddRef( post_ctrl ); }
                }
            }
            else if (cid == XAML_CLASS_IMAGE &&
                     SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IImage, (void **)&img )) && img)
            {
                INT64 t_i0 = ctx->perf ? xaml_perf_now_us() : 0;
                render_image( ctx, img, bounds );
                if (ctx->perf) { ctx->perf_image_calls++; ctx->perf_image_us += xaml_perf_now_us() - t_i0; }
                IImage_Release( img );
            }
            else if (cid == XAML_CLASS_FONT_ICON &&
                     SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IFontIcon, (void **)&ficon )) && ficon)
            {
                render_font_icon( ctx, elem, ficon, bounds );
                IFontIcon_Release( ficon );
            }
            else if (cid == XAML_CLASS_SYMBOL_ICON &&
                     SUCCEEDED(IInspectable_QueryInterface( outer, &IID_ISymbolIcon, (void **)&sicon )) && sicon)
            {
                render_symbol_icon( ctx, elem, sicon, bounds );
                ISymbolIcon_Release( sicon );
            }
            else if (cid == XAML_CLASS_PATH_ICON &&
                     SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IPathIcon, (void **)&picon )) && picon)
            {
                render_path_icon( ctx, elem, picon, bounds );
                IPathIcon_Release( picon );
            }
            else if (cid == XAML_CLASS_BITMAP_ICON &&
                     SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IBitmapIcon, (void **)&bicon )) && bicon)
            {
                render_bitmap_icon( ctx, bicon, bounds );
                IBitmapIcon_Release( bicon );
            }
            else if (is_cp_cls || (elem->obj.is_control && !has_template))
            {
                render_content_string( ctx, elem, ctrl, bounds );
            }
            if (elem->children_count == 0 && elem->obj.outer != &elem->obj.inner_inspectable)
            {
                HSTRING hrcn = NULL;
                if (SUCCEEDED(IInspectable_GetRuntimeClassName( outer, &hrcn )) && hrcn)
                {
                    const WCHAR *rcn = WindowsGetStringRawBuffer( hrcn, NULL );
                    if (rcn && !wcscmp( rcn, L"Microsoft.UI.Xaml.Controls.AnimatedIcon" ))
                        render_animated_icon_fallback( ctx, elem, bounds );
                    WindowsDeleteString( hrcn );
                }
            }
            if (ctrl) IControl_Release( ctrl );
        }

        if (self_visible && elem->child_visual)
            render_composition_visual( ctx, elem->child_visual, bounds, 0 );

        /* Invoke custom hooks->render if provided */
        if (self_visible)
        {
            for (hooks = elem->obj.hooks; hooks; hooks = hooks->base)
            {
                if (hooks->render)
                {
                    hooks->render( elem, ctx );
                    break;
                }
            }
        }

        /* Apply ScrollViewer / ScrollContentPresenter viewport clip & scroll offset before painting children */
        {
            BOOL skip_children = FALSE;
            if (outer)
            {
                IScrollViewer *sv = NULL;
                IScrollContentPresenter *scp = NULL;
                IViewbox *vb = NULL;
                if (cid == XAML_CLASS_SCROLL_VIEWER &&
                    SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IScrollViewer, (void **)&sv )) && sv)
                {
                    DOUBLE hoff = 0.0, voff = 0.0;
                    D2D1_MATRIX_3X2_F scroll_m = d2d_matrix_identity();
                    D2D1_MATRIX_3X2_F cur_m, next_m;
                    IScrollViewer_get_HorizontalOffset( sv, &hoff );
                    IScrollViewer_get_VerticalOffset( sv, &voff );
                    IScrollViewer_Release( sv );

                    if (w > 0.0f && h > 0.0f)
                    {
                        if (axis_aligned)
                        {
                            FLOAT cx0 = combined_xform._31;
                            FLOAT cy0 = combined_xform._32;
                            FLOAT cx1 = combined_xform._31 + w * combined_xform._11;
                            FLOAT cy1 = combined_xform._32 + h * combined_xform._22;
                            if (cx0 > ctx->world_clip.left) ctx->world_clip.left = cx0;
                            if (cy0 > ctx->world_clip.top) ctx->world_clip.top = cy0;
                            if (cx1 < ctx->world_clip.right) ctx->world_clip.right = cx1;
                            if (cy1 < ctx->world_clip.bottom) ctx->world_clip.bottom = cy1;
                            if (ctx->world_clip.right <= ctx->world_clip.left || ctx->world_clip.bottom <= ctx->world_clip.top)
                                skip_children = TRUE;
                        }
                        if (!skip_children)
                        {
                            ID2D1HwndRenderTarget_PushAxisAlignedClip( ctx->rt, &bounds, D2D1_ANTIALIAS_MODE_ALIASED );
                            pushed_scroll_clip = TRUE;
                        }
                    }
                    if (!skip_children && (hoff != 0.0 || voff != 0.0))
                    {
                        ID2D1HwndRenderTarget_GetTransform( ctx->rt, &cur_m );
                        scroll_m._31 = -(FLOAT)hoff;
                        scroll_m._32 = -(FLOAT)voff;
                        next_m = d2d_matrix_multiply( &scroll_m, &cur_m );
                        ID2D1HwndRenderTarget_SetTransform( ctx->rt, &next_m );
                    }
                }
                else if (cid == XAML_CLASS_SCROLL_CONTENT_PRESENTER &&
                         SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IScrollContentPresenter, (void **)&scp )) && scp)
                {
                    IScrollContentPresenter_Release( scp );
                    if (w > 0.0f && h > 0.0f)
                    {
                        if (axis_aligned)
                        {
                            FLOAT cx0 = combined_xform._31;
                            FLOAT cy0 = combined_xform._32;
                            FLOAT cx1 = combined_xform._31 + w * combined_xform._11;
                            FLOAT cy1 = combined_xform._32 + h * combined_xform._22;
                            if (cx0 > ctx->world_clip.left) ctx->world_clip.left = cx0;
                            if (cy0 > ctx->world_clip.top) ctx->world_clip.top = cy0;
                            if (cx1 < ctx->world_clip.right) ctx->world_clip.right = cx1;
                            if (cy1 < ctx->world_clip.bottom) ctx->world_clip.bottom = cy1;
                            if (ctx->world_clip.right <= ctx->world_clip.left || ctx->world_clip.bottom <= ctx->world_clip.top)
                                skip_children = TRUE;
                        }
                        if (!skip_children)
                        {
                            ID2D1HwndRenderTarget_PushAxisAlignedClip( ctx->rt, &bounds, D2D1_ANTIALIAS_MODE_ALIASED );
                            pushed_scroll_clip = TRUE;
                        }
                    }
                }
                else if (cid == XAML_CLASS_VIEWBOX &&
                         SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IViewbox, (void **)&vb )) && vb)
                {
                    IUIElement *vch = NULL;
                    Stretch st = Stretch_Uniform;
                    IViewbox_get_Child( vb, &vch );
                    IViewbox_get_Stretch( vb, &st );
                    IViewbox_Release( vb );
                    if (vch && st != Stretch_None && w > 0.0f && h > 0.0f)
                    {
                        Size csz = { 0, 0 };
                        IUIElement_get_DesiredSize( vch, &csz );
                        if (csz.Width > 0.5f && csz.Height > 0.5f)
                        {
                            FLOAT sx = w / csz.Width, sy = h / csz.Height;
                            D2D1_MATRIX_3X2_F sm = d2d_matrix_identity(), cur_m, next_m;
                            if (st == Stretch_Uniform) { FLOAT s = sx < sy ? sx : sy; sx = sy = s; }
                            else if (st == Stretch_UniformToFill) { FLOAT s = sx > sy ? sx : sy; sx = sy = s; }
                            sm._11 = sx; sm._22 = sy;
                            sm._31 = (w - csz.Width * sx) * 0.5f;
                            sm._32 = (h - csz.Height * sy) * 0.5f;
                            ID2D1HwndRenderTarget_GetTransform( ctx->rt, &cur_m );
                            next_m = d2d_matrix_multiply( &sm, &cur_m );
                            ID2D1HwndRenderTarget_SetTransform( ctx->rt, &next_m );
                        }
                        IUIElement_Release( vch );
                    }
                }
            }

            /* Recurse into visual children */
            if (!skip_children)
            {
                struct xaml_uielement **child_list = children;
                INT64 t_c0 = ctx->perf ? xaml_perf_now_us() : 0;
                child_count = xaml_visual_collect_children( elem, children, ARRAY_SIZE( children ), &child_list );
                if (ctx->perf) ctx->perf_collect_us += xaml_perf_now_us() - t_c0;
                for (i = 0; i < child_count; i++)
                    render_element_recursive( ctx, child_list[i], depth + 1 );
                if (child_list != children) free( child_list );
            }
        }

        if (post_tbox)
        {
            render_textbox_text( ctx, elem, post_tbox, post_ctrl, bounds );
            ITextBox_Release( post_tbox );
        }
        if (post_asb)
        {
            /* Only draw fallback ASB chrome/text/icon if template didn't provide a templated TextBox child */
            IInspectable *tb_part = NULL;
            BOOL has_templated_tb = FALSE;
            if (SUCCEEDED(xaml_frameworkelement_find_name_walk( elem, L"TextBox", &tb_part )) && tb_part)
            {
                struct xaml_uielement *tb_ui = xaml_uielement_from_inspectable( tb_part );
                if (tb_ui && xaml_control_has_template_root( tb_ui ))
                    has_templated_tb = TRUE;
                IInspectable_Release( tb_part );
            }
            if (!has_templated_tb)
                render_autosuggest_box( ctx, post_asb, post_ctrl, bounds );
            IAutoSuggestBox_Release( post_asb );
        }
        if (post_ctrl) IControl_Release( post_ctrl );
    }

    elem->render_dirty = FALSE;

    if (pushed_scroll_clip) ID2D1HwndRenderTarget_PopAxisAlignedClip( ctx->rt );
    ctx->is_dark_theme = prev_dark;
    }
    ctx->effective_opacity = prev_opacity;
    if (pushed_clip) ID2D1HwndRenderTarget_PopAxisAlignedClip( ctx->rt );
    ctx->world_clip = saved_world_clip;
    ID2D1HwndRenderTarget_SetTransform( ctx->rt, &prev_xform );
    }
}

/* ============================================================================
 * Render Target Lifecycle & Frame Rendering
 * ============================================================================ */
static ID2D1HwndRenderTarget *ensure_window_rt( struct xaml_window_render_state *state )
{
    ID2D1Factory *factory;
    RECT rc;
    UINT32 w, h;
    D2D1_RENDER_TARGET_PROPERTIES rt_props;
    D2D1_HWND_RENDER_TARGET_PROPERTIES hwnd_props;
    HRESULT hr;

    if (!state || !state->hwnd || !IsWindow( state->hwnd )) return NULL;
    if (state->rt) return state->rt;
    if (state->rt_failed) return NULL;

    factory = ensure_d2d_factory();
    if (!factory)
    {
        state->rt_failed = TRUE;
        return NULL;
    }

    if (!GetClientRect( state->hwnd, &rc )) return NULL;
    w = (rc.right > rc.left) ? (UINT32)(rc.right - rc.left) : 1;
    h = (rc.bottom > rc.top) ? (UINT32)(rc.bottom - rc.top) : 1;

    memset( &rt_props, 0, sizeof(rt_props) );
    rt_props.type = D2D1_RENDER_TARGET_TYPE_DEFAULT;
    rt_props.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    rt_props.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
    rt_props.dpiX = 96.0f;
    rt_props.dpiY = 96.0f;
    rt_props.usage = D2D1_RENDER_TARGET_USAGE_NONE;
    rt_props.minLevel = D2D1_FEATURE_LEVEL_DEFAULT;

    hwnd_props.hwnd = state->hwnd;
    hwnd_props.pixelSize.width = w;
    hwnd_props.pixelSize.height = h;
    hwnd_props.presentOptions = D2D1_PRESENT_OPTIONS_NONE;

    hr = ID2D1Factory_CreateHwndRenderTarget( factory, &rt_props, &hwnd_props, &state->rt );
    if (FAILED(hr))
    {
        /* Fallback to software D2D1 render target when hardware D2D1 is unavailable */
        rt_props.type = D2D1_RENDER_TARGET_TYPE_SOFTWARE;
        hr = ID2D1Factory_CreateHwndRenderTarget( factory, &rt_props, &hwnd_props, &state->rt );
    }
    if (FAILED(hr))
    {
        WARN( "CreateHwndRenderTarget failed for hwnd %p: %#lx (GDI fallback)\n", state->hwnd, hr );
        state->rt = NULL;
        state->rt_failed = TRUE;
        return NULL;
    }

    state->rt_width = w;
    state->rt_height = h;
    return state->rt;
}

static void render_gdi_fallback( struct xaml_window_render_state *state, HDC hdc )
{
    RECT rc;
    HBRUSH br;
    BOOL dark;
    if (!state || !state->hwnd || !hdc) return;
    if (!GetClientRect( state->hwnd, &rc )) return;
    dark = is_window_dark_theme( state->win );
    br = CreateSolidBrush( dark ? RGB( 32, 32, 32 ) : RGB( 255, 255, 255 ) );
    if (br)
    {
        FillRect( hdc, &rc, br );
        DeleteObject( br );
    }
}

static HRESULT render_window_frame( struct xaml_window_render_state *state, HDC paint_hdc )
{
    ID2D1HwndRenderTarget *rt;
    struct xaml_window *win;
    BOOL dark;
    D2D1_COLOR_F bg;
    HRESULT hr;
    ULONGLONG t0;
    BOOL perf = xaml_perf_enabled();
    INT64 pt0 = perf ? xaml_perf_now_us() : 0;
    INT64 pt_layout = 0, pt_tree = 0, pt_end = 0;
    struct xaml_render_context last_ctx;

    memset( &last_ctx, 0, sizeof(last_ctx) );
    if (!state || !state->win) return S_OK;
    if (state->in_paint) return S_OK;
    state->in_paint = TRUE;
    t0 = GetTickCount64();

    win = state->win;
    if (!state->rendering_cb_fired && !state->in_rendering_cb && xaml_composition_target_has_rendering_handlers())
    {
        state->in_rendering_cb = TRUE;
        xaml_composition_target_fire_rendering();
        state->in_rendering_cb = FALSE;
    }
    state->rendering_cb_fired = FALSE;
    if (win->layout_dirty)
    {
        INT64 pl0 = perf ? xaml_perf_now_us() : 0;
        xaml_window_perform_layout( win );
        if (perf) pt_layout = xaml_perf_now_us() - pl0;
    }

    /* Lay out open Popup overlay children against window bounds */
    {
        struct xaml_uielement *pop_children[32];
        UINT32 pop_n = xaml_popup_collect_open( pop_children, NULL, NULL, ARRAY_SIZE( pop_children ) );
        UINT32 pi;
        FLOAT pw = win->bounds.Width > 0.0f ? win->bounds.Width : (FLOAT)state->rt_width;
        FLOAT ph = win->bounds.Height > 0.0f ? win->bounds.Height : (FLOAT)state->rt_height;
        if (pw <= 0.0f) pw = 1024.0f;
        if (ph <= 0.0f) ph = 768.0f;
        for (pi = 0; pi < pop_n; pi++)
        {
            struct xaml_uielement *pc = pop_children[pi];
            if (!pc) continue;
            if (pc->measure_dirty || pc->arrange_dirty || (pc->final_rect.Width <= 0.0f && pc->final_rect.Height <= 0.0f))
            {
                Size avail = { pw, ph };
                Size desired = { 0.0f, 0.0f };
                Rect arrange_rc;
                xaml_frameworkelement_fire_loaded_tree( pc );
                IUIElement_Measure( &pc->IUIElement_iface, avail );
                IUIElement_get_DesiredSize( &pc->IUIElement_iface, &desired );
                arrange_rc.X = 0.0f;
                arrange_rc.Y = 0.0f;
                arrange_rc.Width = desired.Width > 0.0f ? desired.Width : pw;
                arrange_rc.Height = desired.Height > 0.0f ? desired.Height : ph;
                IUIElement_Arrange( &pc->IUIElement_iface, arrange_rc );
            }
        }
    }

    rt = ensure_window_rt( state );
    if (!rt)
    {
        if (paint_hdc) render_gdi_fallback( state, paint_hdc );
        win->render_dirty = FALSE;
        state->in_paint = FALSE;
        return S_OK;
    }

    /* Resize render target if client rect changed */
    if (state->hwnd && IsWindow( state->hwnd ))
    {
        RECT rc;
        if (GetClientRect( state->hwnd, &rc ))
        {
            UINT32 cw = (rc.right > rc.left) ? (UINT32)(rc.right - rc.left) : 1;
            UINT32 ch = (rc.bottom > rc.top) ? (UINT32)(rc.bottom - rc.top) : 1;
            if (cw != state->rt_width || ch != state->rt_height)
            {
                D2D1_SIZE_U sz = { cw, ch };
                if (SUCCEEDED(ID2D1HwndRenderTarget_Resize( rt, &sz )))
                {
                    state->rt_width = cw;
                    state->rt_height = ch;
                }
            }
        }
    }

    dark = is_window_dark_theme( win );
    bg = dark ? make_d2d_color( 0.125f, 0.125f, 0.125f, 1.0f )
              : make_d2d_color( 1.000f, 1.000f, 1.000f, 1.0f );

    ID2D1HwndRenderTarget_BeginDraw( rt );
    {
        D2D1_MATRIX_3X2_F ident = d2d_matrix_identity();
        ID2D1HwndRenderTarget_SetTransform( rt, &ident );
        ID2D1HwndRenderTarget_Clear( rt, &bg );

        if (win->content)
        {
            struct xaml_uielement *root = xaml_uielement_from_inspectable( (IInspectable *)win->content );
            if (root)
            {
                struct xaml_render_context ctx;
                INT64 ptr0 = perf ? xaml_perf_now_us() : 0;
                memset( &ctx, 0, sizeof(ctx) );
                ctx.win = win;
                ctx.state = state;
                ctx.rt = rt;
                ctx.dwrite = ensure_dwrite_factory();
                ctx.is_dark_theme = dark;
                ctx.effective_opacity = 1.0f;
                ctx.hovered = xaml_input_get_hovered_element( win );
                ctx.pressed = xaml_input_get_pressed_element( win );
                ctx.focused = xaml_input_get_focused_element( win );
                ctx.world_clip.left = 0.0f;
                ctx.world_clip.top = 0.0f;
                ctx.world_clip.right = (FLOAT)(state->rt_width ? state->rt_width : 1024);
                ctx.world_clip.bottom = (FLOAT)(state->rt_height ? state->rt_height : 768);
                ctx.perf = perf;
                render_element_recursive( &ctx, root, 0 );
                if (perf)
                {
                    pt_tree = xaml_perf_now_us() - ptr0;
                    last_ctx = ctx;
                }
            }
        }

        /* Render open Popups in top-most PopupRoot overlay pass */
        {
            struct xaml_uielement *pop_children[32];
            DOUBLE pop_hx[32], pop_vy[32];
            UINT32 pop_n = xaml_popup_collect_open( pop_children, pop_hx, pop_vy, ARRAY_SIZE( pop_children ) );
            if (pop_n > 0)
            {
                struct xaml_render_context pctx;
                UINT32 pi;
                memset( &pctx, 0, sizeof(pctx) );
                pctx.win = win;
                pctx.state = state;
                pctx.rt = rt;
                pctx.dwrite = ensure_dwrite_factory();
                pctx.is_dark_theme = dark;
                pctx.effective_opacity = 1.0f;
                pctx.hovered = xaml_input_get_hovered_element( win );
                pctx.pressed = xaml_input_get_pressed_element( win );
                pctx.focused = xaml_input_get_focused_element( win );
                pctx.world_clip.left = 0.0f;
                pctx.world_clip.top = 0.0f;
                pctx.world_clip.right = (FLOAT)(state->rt_width ? state->rt_width : 1024);
                pctx.world_clip.bottom = (FLOAT)(state->rt_height ? state->rt_height : 768);
                for (pi = 0; pi < pop_n; pi++)
                {
                    D2D1_MATRIX_3X2_F pop_m = d2d_matrix_identity();
                    struct xaml_frameworkelement *pfe = pop_children[pi]
                        ? xaml_frameworkelement_from_inspectable( pop_children[pi]->obj.outer ) : NULL;
                    pctx.is_dark_theme = (xaml_frameworkelement_get_actual_theme( pfe ) == ElementTheme_Dark);
                    pop_m._31 = (FLOAT)pop_hx[pi];
                    pop_m._32 = (FLOAT)pop_vy[pi];
                    ID2D1HwndRenderTarget_SetTransform( rt, &pop_m );
                    render_element_recursive( &pctx, pop_children[pi], 0 );
                }
                ID2D1HwndRenderTarget_SetTransform( rt, &ident );
            }
        }
    }
    {
        INT64 pe0 = perf ? xaml_perf_now_us() : 0;
        hr = ID2D1HwndRenderTarget_EndDraw( rt, NULL, NULL );
        if (perf) pt_end = xaml_perf_now_us() - pe0;
    }
    if (hr == D2DERR_RECREATE_TARGET)
    {
        WARN( "D2DERR_RECREATE_TARGET on hwnd %p, discarding render target\n", state->hwnd );
        release_window_rt( state );
        state->rt_failed = FALSE;
    }

    win->render_dirty = FALSE;
    state->in_paint = FALSE;
    if (perf)
    {
        INT64 pt_tot = xaml_perf_now_us() - pt0;
        MESSAGE( "[XAML_PERF] frame total=%.2fms layout=%.2fms tree=%.2fms enddraw=%.2fms | nodes=%u/%u text=%u(lay=%.2f,draw=%.2f) img=%u(%.2f) ch=%.2f\n",
                 pt_tot / 1000.0, pt_layout / 1000.0, pt_tree / 1000.0, pt_end / 1000.0,
                 last_ctx.perf_nodes_visible, last_ctx.perf_nodes_visited,
                 last_ctx.perf_text_calls, last_ctx.perf_text_layout_us / 1000.0, last_ctx.perf_text_draw_us / 1000.0,
                 last_ctx.perf_image_calls, last_ctx.perf_image_us / 1000.0, last_ctx.perf_collect_us / 1000.0 );
    }
    xaml_composition_target_fire_rendered( (INT64)(GetTickCount64() - t0) * 10000 );
    return S_OK;
}

/* ============================================================================
 * Per-Window HWND Subclassing (GWLP_WNDPROC + Window Property)
 * ============================================================================ */
static LRESULT CALLBACK xaml_render_wndproc( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam )
{
    struct xaml_window_render_state *state = (struct xaml_window_render_state *)GetPropW( hwnd, XAML_RENDER_PROP );
    WNDPROC orig_proc = state ? state->orig_wndproc : NULL;

    if (!state) return DefWindowProcW( hwnd, msg, wparam, lparam );

    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1;

    case WM_XAML_IMAGE_READY:
        InterlockedExchange( &g_image_ready_pending, 0 );
        xaml_image_source_pump_completions();
        return 0;

    case WM_TIMER:
        if (wparam == XAML_RENDER_TIMER_ID)
        {
            BOOL has_ct = xaml_composition_target_has_rendering_handlers();
            BOOL has_sc = xaml_swapchain_bg_panel_has_active();
            if (has_ct || has_sc)
            {
                if (has_ct && !state->in_rendering_cb && !state->in_paint)
                {
                    state->in_rendering_cb = TRUE;
                    xaml_composition_target_fire_rendering();
                    state->in_rendering_cb = FALSE;
                    state->rendering_cb_fired = TRUE;
                }
                if (state->win && (has_sc || state->win->layout_dirty || state->win->render_dirty))
                    InvalidateRect( hwnd, NULL, FALSE );
            }
            else
            {
                KillTimer( hwnd, XAML_RENDER_TIMER_ID );
                state->timer_active = FALSE;
            }
            return 0;
        }
        break;

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint( hwnd, &ps );
        render_window_frame( state, hdc );
        EndPaint( hwnd, &ps );
        return 0;
    }

    case WM_SIZE:
    {
        UINT32 w = LOWORD( lparam );
        UINT32 h = HIWORD( lparam );
        if (state->win)
        {
            if (w > 0 && h > 0)
            {
                state->win->bounds.Width = (FLOAT)w;
                state->win->bounds.Height = (FLOAT)h;
            }
            if (state->rt && w > 0 && h > 0)
            {
                D2D1_SIZE_U sz = { w, h };
                if (SUCCEEDED(ID2D1HwndRenderTarget_Resize( state->rt, &sz )))
                {
                    state->rt_width = w;
                    state->rt_height = h;
                }
            }
            state->win->layout_dirty = TRUE;
            state->win->render_dirty = TRUE;
            InvalidateRect( hwnd, NULL, FALSE );
        }
        break;
    }

    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP:
    case WM_MOUSEMOVE:
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
    case WM_MOUSELEAVE:
    case WM_CAPTURECHANGED:
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_CHAR:
    {
        LRESULT input_res = 0;
        BOOL perf = xaml_perf_enabled() && (msg == WM_MOUSEWHEEL || msg == WM_MOUSEHWHEEL || msg == WM_LBUTTONUP || msg == WM_MOUSEMOVE);
        INT64 it0;
        BOOL handled;

        /* Coalesce consecutive queued mouse wheel ticks into a single smooth scroll step */
        if (msg == WM_MOUSEWHEEL || msg == WM_MOUSEHWHEEL)
        {
            INT32 total_delta = (short)HIWORD( wparam );
            WORD keys = LOWORD( wparam );
            MSG next_msg;
            while (PeekMessageW( &next_msg, hwnd, msg, msg, PM_REMOVE ))
            {
                if (LOWORD( next_msg.wParam ) != keys)
                {
                    PostMessageW( hwnd, next_msg.message, next_msg.wParam, next_msg.lParam );
                    break;
                }
                total_delta += (short)HIWORD( next_msg.wParam );
                lparam = next_msg.lParam;
            }
            if (total_delta > 32767) total_delta = 32767;
            if (total_delta < -32768) total_delta = -32768;
            wparam = MAKEWPARAM( keys, (WORD)(short)total_delta );
        }

        it0 = perf ? xaml_perf_now_us() : 0;
        handled = xaml_input_handle_window_message( state->win, hwnd, msg, wparam, lparam, &input_res );
        if (perf)
        {
            INT64 dt = xaml_perf_now_us() - it0;
            if (msg != WM_MOUSEMOVE || dt >= 2000)
                MESSAGE( "[XAML_PERF] input msg=0x%x total=%.2fms\n", msg, dt / 1000.0 );
        }
        if (handled)
            return input_res;
        break;
    }

    case WM_DESTROY:
    {
        if (state->timer_active)
        {
            KillTimer( hwnd, XAML_RENDER_TIMER_ID );
            state->timer_active = FALSE;
        }
        RemovePropW( hwnd, XAML_RENDER_PROP );
        if (orig_proc)
            SetWindowLongPtrW( hwnd, GWLP_WNDPROC, (LONG_PTR)orig_proc );
        state->orig_wndproc = NULL;
        state->hwnd = NULL;
        release_window_rt( state );
        if (state->win)
            xaml_input_on_window_destroyed( state->win );
        if (orig_proc)
            return CallWindowProcW( orig_proc, hwnd, msg, wparam, lparam );
        return DefWindowProcW( hwnd, msg, wparam, lparam );
    }

    default:
        break;
    }

    if (orig_proc)
        return CallWindowProcW( orig_proc, hwnd, msg, wparam, lparam );
    return DefWindowProcW( hwnd, msg, wparam, lparam );
}

static void attach_hwnd_subclass( struct xaml_window_render_state *state, HWND hwnd )
{
    WNDPROC prev;
    if (!state || !hwnd || !IsWindow( hwnd )) return;
    if (state->hwnd == hwnd && state->orig_wndproc) return;

    /* Detach from any previous HWND first */
    if (state->hwnd && state->orig_wndproc && IsWindow( state->hwnd ))
    {
        RemovePropW( state->hwnd, XAML_RENDER_PROP );
        SetWindowLongPtrW( state->hwnd, GWLP_WNDPROC, (LONG_PTR)state->orig_wndproc );
        release_window_rt( state );
    }

    state->hwnd = hwnd;
    state->rt_failed = FALSE;
    SetPropW( hwnd, XAML_RENDER_PROP, (HANDLE)state );
    prev = (WNDPROC)SetWindowLongPtrW( hwnd, GWLP_WNDPROC, (LONG_PTR)xaml_render_wndproc );
    if (prev == xaml_render_wndproc)
        state->orig_wndproc = DefWindowProcW;
    else
        state->orig_wndproc = prev;

    if (xaml_composition_target_has_rendering_handlers() && !state->timer_active)
    {
        state->timer_active = TRUE;
        SetTimer( hwnd, XAML_RENDER_TIMER_ID, 16, NULL );
    }
    if (InterlockedCompareExchange( &g_image_ready_pending, 1, 1 ))
        PostMessageW( hwnd, WM_XAML_IMAGE_READY, 0, 0 );
}

static struct xaml_window_render_state *ensure_render_state( struct xaml_window *win )
{
    struct xaml_window_render_state *state = find_render_state( win );
    if (!state)
    {
        state = calloc( 1, sizeof(*state) );
        if (!state) return NULL;
        state->win = win;
        list_init( &state->bitmap_cache );
        list_init( &state->mem_bitmap_cache );
        lock_render();
        list_add_tail( &g_render_windows, &state->entry );
        unlock_render();
    }
    if (win->hwnd && IsWindow( win->hwnd ))
        attach_hwnd_subclass( state, win->hwnd );
    return state;
}

/* ============================================================================
 * xaml_render_backend Implementation & Registration
 * ============================================================================ */
static HRESULT xaml_render_init_window( struct xaml_window *win )
{
    struct xaml_window_render_state *state;
    TRACE( "win %p hwnd %p\n", win, win ? win->hwnd : NULL );
    if (!win) return E_INVALIDARG;
    state = ensure_render_state( win );
    return state ? S_OK : E_OUTOFMEMORY;
}

static void xaml_render_destroy_window( struct xaml_window *win )
{
    struct xaml_window_render_state *state = NULL, *cur, *next;

    TRACE( "win %p\n", win );
    if (!win) return;

    lock_render();
    LIST_FOR_EACH_ENTRY_SAFE( cur, next, &g_render_windows, struct xaml_window_render_state, entry )
    {
        if (cur->win == win)
        {
            list_remove( &cur->entry );
            state = cur;
            break;
        }
    }
    unlock_render();

    xaml_input_on_window_destroyed( win );

    if (state)
    {
        if (state->hwnd && IsWindow( state->hwnd ))
        {
            RemovePropW( state->hwnd, XAML_RENDER_PROP );
            if (state->orig_wndproc)
                SetWindowLongPtrW( state->hwnd, GWLP_WNDPROC, (LONG_PTR)state->orig_wndproc );
        }
        release_window_rt( state );
        free( state );
    }
}

static HRESULT xaml_render_resize_window( struct xaml_window *win, UINT32 width, UINT32 height )
{
    struct xaml_window_render_state *state;
    TRACE( "win %p (%u x %u)\n", win, width, height );
    if (!win) return E_INVALIDARG;
    state = ensure_render_state( win );
    if (!state) return E_OUTOFMEMORY;

    if (state->rt && width > 0 && height > 0)
    {
        D2D1_SIZE_U sz = { width, height };
        if (SUCCEEDED(ID2D1HwndRenderTarget_Resize( state->rt, &sz )))
        {
            state->rt_width = width;
            state->rt_height = height;
        }
    }
    win->layout_dirty = TRUE;
    win->render_dirty = TRUE;
    return S_OK;
}

static HRESULT xaml_render_render_window( struct xaml_window *win )
{
    struct xaml_window_render_state *state;
    if (!win) return E_INVALIDARG;
    state = ensure_render_state( win );
    if (!state) return E_OUTOFMEMORY;
    return render_window_frame( state, NULL );
}

static void xaml_render_invalidate_window( struct xaml_window *win )
{
    struct xaml_window_render_state *state;
    if (!win) return;
    state = ensure_render_state( win );
    win->render_dirty = TRUE;
    if (state && state->hwnd && IsWindow( state->hwnd ))
        InvalidateRect( state->hwnd, NULL, FALSE );
}

static const struct xaml_render_backend g_xaml_render_backend =
{
    xaml_render_init_window,
    xaml_render_destroy_window,
    xaml_render_resize_window,
    xaml_render_render_window,
    xaml_render_invalidate_window,
    xaml_render_measure_text,
};

void xaml_render_init( void )
{
    TRACE( "registering D2D1/DirectWrite/WIC render backend\n" );
    xaml_register_render_backend( &g_xaml_render_backend );
}
