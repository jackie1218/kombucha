/*
 * WinRT RTMediaFrame (Windows.Graphics.Imaging.SoftwareBitmap) Implementation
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

#include "initguid.h"
#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(rtmediaframe);

typedef __FITypedEventHandler_2_Windows__CFoundation__CIMemoryBufferReference_IInspectable membuf_closed_handler;

/* ============================================================================
 * Pixel Format & Alpha Layout Helpers
 * ============================================================================ */

static BOOL format_has_alpha( BitmapPixelFormat format )
{
    switch (format)
    {
    case BitmapPixelFormat_Bgra8:
    case BitmapPixelFormat_Rgba8:
    case BitmapPixelFormat_Rgba16:
        return TRUE;
    default:
        return FALSE;
    }
}

static HRESULT get_default_alpha_mode( BitmapPixelFormat format, BitmapAlphaMode *alpha )
{
    switch (format)
    {
    case BitmapPixelFormat_Bgra8:
    case BitmapPixelFormat_Rgba8:
    case BitmapPixelFormat_Rgba16:
        *alpha = BitmapAlphaMode_Premultiplied;
        return S_OK;
    case BitmapPixelFormat_Gray8:
    case BitmapPixelFormat_Gray16:
    case BitmapPixelFormat_Nv12:
    case BitmapPixelFormat_P010:
    case BitmapPixelFormat_Yuy2:
        *alpha = BitmapAlphaMode_Ignore;
        return S_OK;
    default:
        return E_INVALIDARG;
    }
}

static HRESULT validate_format_and_alpha( BitmapPixelFormat format, BitmapAlphaMode alpha )
{
    if (alpha != BitmapAlphaMode_Premultiplied &&
        alpha != BitmapAlphaMode_Straight &&
        alpha != BitmapAlphaMode_Ignore)
        return E_INVALIDARG;

    switch (format)
    {
    case BitmapPixelFormat_Bgra8:
    case BitmapPixelFormat_Rgba8:
    case BitmapPixelFormat_Rgba16:
        return S_OK;
    case BitmapPixelFormat_Gray8:
    case BitmapPixelFormat_Gray16:
    case BitmapPixelFormat_Nv12:
    case BitmapPixelFormat_P010:
    case BitmapPixelFormat_Yuy2:
        if (alpha != BitmapAlphaMode_Ignore)
            return E_INVALIDARG;
        return S_OK;
    default:
        return E_INVALIDARG;
    }
}

static HRESULT compute_bitmap_layout( BitmapPixelFormat format, INT32 width, INT32 height,
        UINT32 *plane_count, BitmapPlaneDescription planes[2], UINT32 *total_size )
{
    UINT64 stride, plane0_size, plane1_size, total;

    if (width <= 0 || height <= 0)
        return E_INVALIDARG;

    memset( planes, 0, 2 * sizeof(BitmapPlaneDescription) );

    switch (format)
    {
    case BitmapPixelFormat_Bgra8:
    case BitmapPixelFormat_Rgba8:
        stride = (UINT64)width * 4;
        total = stride * (UINT64)height;
        if (stride > INT32_MAX || total > INT32_MAX) return E_INVALIDARG;
        *plane_count = 1;
        planes[0].StartIndex = 0;
        planes[0].Width = width;
        planes[0].Height = height;
        planes[0].Stride = (INT32)stride;
        *total_size = (UINT32)total;
        return S_OK;

    case BitmapPixelFormat_Rgba16:
        stride = (UINT64)width * 8;
        total = stride * (UINT64)height;
        if (stride > INT32_MAX || total > INT32_MAX) return E_INVALIDARG;
        *plane_count = 1;
        planes[0].StartIndex = 0;
        planes[0].Width = width;
        planes[0].Height = height;
        planes[0].Stride = (INT32)stride;
        *total_size = (UINT32)total;
        return S_OK;

    case BitmapPixelFormat_Gray8:
        stride = (UINT64)width;
        total = stride * (UINT64)height;
        if (stride > INT32_MAX || total > INT32_MAX) return E_INVALIDARG;
        *plane_count = 1;
        planes[0].StartIndex = 0;
        planes[0].Width = width;
        planes[0].Height = height;
        planes[0].Stride = (INT32)stride;
        *total_size = (UINT32)total;
        return S_OK;

    case BitmapPixelFormat_Gray16:
        stride = (UINT64)width * 2;
        total = stride * (UINT64)height;
        if (stride > INT32_MAX || total > INT32_MAX) return E_INVALIDARG;
        *plane_count = 1;
        planes[0].StartIndex = 0;
        planes[0].Width = width;
        planes[0].Height = height;
        planes[0].Stride = (INT32)stride;
        *total_size = (UINT32)total;
        return S_OK;

    case BitmapPixelFormat_Yuy2:
        stride = (((UINT64)width + 1) & ~(UINT64)1) * 2;
        total = stride * (UINT64)height;
        if (stride > INT32_MAX || total > INT32_MAX) return E_INVALIDARG;
        *plane_count = 1;
        planes[0].StartIndex = 0;
        planes[0].Width = width;
        planes[0].Height = height;
        planes[0].Stride = (INT32)stride;
        *total_size = (UINT32)total;
        return S_OK;

    case BitmapPixelFormat_Nv12:
        stride = ((UINT64)width + 1) & ~(UINT64)1;
        plane0_size = stride * (UINT64)height;
        plane1_size = stride * (((UINT64)height + 1) / 2);
        total = plane0_size + plane1_size;
        if (stride > INT32_MAX || total > INT32_MAX) return E_INVALIDARG;
        *plane_count = 2;
        planes[0].StartIndex = 0;
        planes[0].Width = width;
        planes[0].Height = height;
        planes[0].Stride = (INT32)stride;
        planes[1].StartIndex = (INT32)plane0_size;
        planes[1].Width = (width + 1) / 2;
        planes[1].Height = (height + 1) / 2;
        planes[1].Stride = (INT32)stride;
        *total_size = (UINT32)total;
        return S_OK;

    case BitmapPixelFormat_P010:
        stride = (((UINT64)width + 1) & ~(UINT64)1) * 2;
        plane0_size = stride * (UINT64)height;
        plane1_size = stride * (((UINT64)height + 1) / 2);
        total = plane0_size + plane1_size;
        if (stride > INT32_MAX || total > INT32_MAX) return E_INVALIDARG;
        *plane_count = 2;
        planes[0].StartIndex = 0;
        planes[0].Width = width;
        planes[0].Height = height;
        planes[0].Stride = (INT32)stride;
        planes[1].StartIndex = (INT32)plane0_size;
        planes[1].Width = (width + 1) / 2;
        planes[1].Height = (height + 1) / 2;
        planes[1].Stride = (INT32)stride;
        *total_size = (UINT32)total;
        return S_OK;

    default:
        return E_INVALIDARG;
    }
}

static BOOL bitmap_format_to_wic_format( BitmapPixelFormat format, BitmapAlphaMode alpha,
        WICPixelFormatGUID *wic_fmt )
{
    switch (format)
    {
    case BitmapPixelFormat_Bgra8:
        if (alpha == BitmapAlphaMode_Premultiplied)
            *wic_fmt = GUID_WICPixelFormat32bppPBGRA;
        else if (alpha == BitmapAlphaMode_Straight)
            *wic_fmt = GUID_WICPixelFormat32bppBGRA;
        else
            *wic_fmt = GUID_WICPixelFormat32bppBGR;
        return TRUE;
    case BitmapPixelFormat_Rgba8:
        if (alpha == BitmapAlphaMode_Premultiplied)
            *wic_fmt = GUID_WICPixelFormat32bppPRGBA;
        else if (alpha == BitmapAlphaMode_Straight)
            *wic_fmt = GUID_WICPixelFormat32bppRGBA;
        else
            *wic_fmt = GUID_WICPixelFormat32bppRGB;
        return TRUE;
    case BitmapPixelFormat_Rgba16:
        if (alpha == BitmapAlphaMode_Premultiplied)
            *wic_fmt = GUID_WICPixelFormat64bppPRGBA;
        else if (alpha == BitmapAlphaMode_Straight)
            *wic_fmt = GUID_WICPixelFormat64bppRGBA;
        else
            *wic_fmt = GUID_WICPixelFormat64bppRGB;
        return TRUE;
    case BitmapPixelFormat_Gray8:
        *wic_fmt = GUID_WICPixelFormat8bppGray;
        return TRUE;
    case BitmapPixelFormat_Gray16:
        *wic_fmt = GUID_WICPixelFormat16bppGray;
        return TRUE;
    default:
        return FALSE;
    }
}

static BOOL wic_format_to_bitmap_format( const WICPixelFormatGUID *wic_fmt,
        BitmapPixelFormat *format, BitmapAlphaMode *alpha )
{
    if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat32bppPBGRA ))
    {
        *format = BitmapPixelFormat_Bgra8;
        *alpha = BitmapAlphaMode_Premultiplied;
        return TRUE;
    }
    if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat32bppBGRA ))
    {
        *format = BitmapPixelFormat_Bgra8;
        *alpha = BitmapAlphaMode_Straight;
        return TRUE;
    }
    if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat32bppBGR ))
    {
        *format = BitmapPixelFormat_Bgra8;
        *alpha = BitmapAlphaMode_Ignore;
        return TRUE;
    }
    if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat32bppPRGBA ))
    {
        *format = BitmapPixelFormat_Rgba8;
        *alpha = BitmapAlphaMode_Premultiplied;
        return TRUE;
    }
    if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat32bppRGBA ))
    {
        *format = BitmapPixelFormat_Rgba8;
        *alpha = BitmapAlphaMode_Straight;
        return TRUE;
    }
    if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat32bppRGB ))
    {
        *format = BitmapPixelFormat_Rgba8;
        *alpha = BitmapAlphaMode_Ignore;
        return TRUE;
    }
    if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat64bppPRGBA ))
    {
        *format = BitmapPixelFormat_Rgba16;
        *alpha = BitmapAlphaMode_Premultiplied;
        return TRUE;
    }
    if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat64bppRGBA ))
    {
        *format = BitmapPixelFormat_Rgba16;
        *alpha = BitmapAlphaMode_Straight;
        return TRUE;
    }
    if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat64bppRGB ))
    {
        *format = BitmapPixelFormat_Rgba16;
        *alpha = BitmapAlphaMode_Ignore;
        return TRUE;
    }
    if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat8bppGray ))
    {
        *format = BitmapPixelFormat_Gray8;
        *alpha = BitmapAlphaMode_Ignore;
        return TRUE;
    }
    if (IsEqualGUID( wic_fmt, &GUID_WICPixelFormat16bppGray ))
    {
        *format = BitmapPixelFormat_Gray16;
        *alpha = BitmapAlphaMode_Ignore;
        return TRUE;
    }
    return FALSE;
}

static BOOL is_convertible_format( BitmapPixelFormat format )
{
    switch (format)
    {
    case BitmapPixelFormat_Bgra8:
    case BitmapPixelFormat_Rgba8:
    case BitmapPixelFormat_Rgba16:
    case BitmapPixelFormat_Gray8:
    case BitmapPixelFormat_Gray16:
        return TRUE;
    default:
        return FALSE;
    }
}

static void convert_pixels( const BYTE *src, BitmapPixelFormat src_fmt, BitmapAlphaMode src_alpha,
        BYTE *dst, BitmapPixelFormat dst_fmt, BitmapAlphaMode dst_alpha,
        INT32 width, INT32 height )
{
    UINT64 count = (UINT64)width * (UINT64)height;
    UINT64 i;

    if (src_fmt == dst_fmt && src_alpha == dst_alpha)
    {
        UINT32 bpp = 4;
        if (src_fmt == BitmapPixelFormat_Gray8) bpp = 1;
        else if (src_fmt == BitmapPixelFormat_Gray16) bpp = 2;
        else if (src_fmt == BitmapPixelFormat_Rgba16) bpp = 8;
        memcpy( dst, src, (size_t)(count * bpp) );
        return;
    }

    /* Fast exact 8-bit path when both formats are Bgra8/Rgba8/Gray8 */
    if ((src_fmt == BitmapPixelFormat_Bgra8 || src_fmt == BitmapPixelFormat_Rgba8 || src_fmt == BitmapPixelFormat_Gray8) &&
        (dst_fmt == BitmapPixelFormat_Bgra8 || dst_fmt == BitmapPixelFormat_Rgba8 || dst_fmt == BitmapPixelFormat_Gray8))
    {
        for (i = 0; i < count; i++)
        {
            UINT32 r = 0, g = 0, b = 0, a = 255;

            if (src_fmt == BitmapPixelFormat_Bgra8)
            {
                const BYTE *p = src + i * 4;
                b = p[0]; g = p[1]; r = p[2];
                a = (src_alpha == BitmapAlphaMode_Ignore) ? 255 : p[3];
            }
            else if (src_fmt == BitmapPixelFormat_Rgba8)
            {
                const BYTE *p = src + i * 4;
                r = p[0]; g = p[1]; b = p[2];
                a = (src_alpha == BitmapAlphaMode_Ignore) ? 255 : p[3];
            }
            else /* Gray8 */
            {
                r = g = b = src[i];
                a = 255;
            }

            if (src_alpha == BitmapAlphaMode_Premultiplied && format_has_alpha( src_fmt ))
            {
                if (a == 0)
                {
                    r = g = b = 0;
                }
                else if (a < 255)
                {
                    r = (r * 255 + a / 2) / a; if (r > 255) r = 255;
                    g = (g * 255 + a / 2) / a; if (g > 255) g = 255;
                    b = (b * 255 + a / 2) / a; if (b > 255) b = 255;
                }
            }

            if (dst_fmt == BitmapPixelFormat_Gray8)
            {
                /* BT.601 luminance */
                dst[i] = (BYTE)((r * 19595 + g * 38470 + b * 7471 + 32768) >> 16);
            }
            else
            {
                BYTE *q = dst + i * 4;
                if (dst_alpha == BitmapAlphaMode_Premultiplied)
                {
                    r = (r * a + 127) / 255;
                    g = (g * a + 127) / 255;
                    b = (b * a + 127) / 255;
                }
                else if (dst_alpha == BitmapAlphaMode_Ignore)
                {
                    a = 255;
                }

                if (dst_fmt == BitmapPixelFormat_Bgra8)
                {
                    q[0] = (BYTE)b; q[1] = (BYTE)g; q[2] = (BYTE)r; q[3] = (BYTE)a;
                }
                else /* Rgba8 */
                {
                    q[0] = (BYTE)r; q[1] = (BYTE)g; q[2] = (BYTE)b; q[3] = (BYTE)a;
                }
            }
        }
        return;
    }

    /* General 16-bit normalized path for Rgba16 / Gray16 / mixed conversions */
    for (i = 0; i < count; i++)
    {
        UINT32 r = 0, g = 0, b = 0, a = 65535;

        switch (src_fmt)
        {
        case BitmapPixelFormat_Bgra8:
        {
            const BYTE *p = src + i * 4;
            b = p[0] * 257u; g = p[1] * 257u; r = p[2] * 257u;
            a = (src_alpha == BitmapAlphaMode_Ignore) ? 65535u : p[3] * 257u;
            break;
        }
        case BitmapPixelFormat_Rgba8:
        {
            const BYTE *p = src + i * 4;
            r = p[0] * 257u; g = p[1] * 257u; b = p[2] * 257u;
            a = (src_alpha == BitmapAlphaMode_Ignore) ? 65535u : p[3] * 257u;
            break;
        }
        case BitmapPixelFormat_Rgba16:
        {
            const UINT16 *p = (const UINT16 *)src + i * 4;
            r = p[0]; g = p[1]; b = p[2];
            a = (src_alpha == BitmapAlphaMode_Ignore) ? 65535u : p[3];
            break;
        }
        case BitmapPixelFormat_Gray8:
            r = g = b = src[i] * 257u;
            a = 65535u;
            break;
        case BitmapPixelFormat_Gray16:
        {
            const UINT16 *p = (const UINT16 *)src + i;
            r = g = b = p[0];
            a = 65535u;
            break;
        }
        default:
            break;
        }

        if (src_alpha == BitmapAlphaMode_Premultiplied && format_has_alpha( src_fmt ))
        {
            if (a == 0)
            {
                r = g = b = 0;
            }
            else if (a < 65535u)
            {
                r = (UINT32)(((UINT64)r * 65535u + a / 2) / a); if (r > 65535u) r = 65535u;
                g = (UINT32)(((UINT64)g * 65535u + a / 2) / a); if (g > 65535u) g = 65535u;
                b = (UINT32)(((UINT64)b * 65535u + a / 2) / a); if (b > 65535u) b = 65535u;
            }
        }

        if (format_has_alpha( dst_fmt ))
        {
            if (dst_alpha == BitmapAlphaMode_Premultiplied)
            {
                r = (UINT32)(((UINT64)r * a + 32767u) / 65535u);
                g = (UINT32)(((UINT64)g * a + 32767u) / 65535u);
                b = (UINT32)(((UINT64)b * a + 32767u) / 65535u);
            }
            else if (dst_alpha == BitmapAlphaMode_Ignore)
            {
                a = 65535u;
            }
        }

        switch (dst_fmt)
        {
        case BitmapPixelFormat_Bgra8:
        {
            BYTE *q = dst + i * 4;
            q[0] = (BYTE)((b + 128u) / 257u);
            q[1] = (BYTE)((g + 128u) / 257u);
            q[2] = (BYTE)((r + 128u) / 257u);
            q[3] = (BYTE)((a + 128u) / 257u);
            break;
        }
        case BitmapPixelFormat_Rgba8:
        {
            BYTE *q = dst + i * 4;
            q[0] = (BYTE)((r + 128u) / 257u);
            q[1] = (BYTE)((g + 128u) / 257u);
            q[2] = (BYTE)((b + 128u) / 257u);
            q[3] = (BYTE)((a + 128u) / 257u);
            break;
        }
        case BitmapPixelFormat_Rgba16:
        {
            UINT16 *q = (UINT16 *)dst + i * 4;
            q[0] = (UINT16)r;
            q[1] = (UINT16)g;
            q[2] = (UINT16)b;
            q[3] = (UINT16)a;
            break;
        }
        case BitmapPixelFormat_Gray8:
        {
            UINT32 y = (UINT32)(((UINT64)r * 19595u + (UINT64)g * 38470u + (UINT64)b * 7471u + 32768u) >> 16);
            dst[i] = (BYTE)((y + 128u) / 257u);
            break;
        }
        case BitmapPixelFormat_Gray16:
        {
            UINT16 *q = (UINT16 *)dst + i;
            UINT32 y = (UINT32)(((UINT64)r * 19595u + (UINT64)g * 38470u + (UINT64)b * 7471u + 32768u) >> 16);
            q[0] = (UINT16)y;
            break;
        }
        default:
            break;
        }
    }
}

/* ============================================================================
 * Shared Backing Pixel Store
 * ============================================================================ */

struct bitmap_data
{
    LONG ref;
    SRWLOCK lock;
    BitmapPixelFormat format;
    BitmapAlphaMode alpha;
    INT32 width;
    INT32 height;
    UINT32 plane_count;
    BitmapPlaneDescription planes[2];
    UINT32 size;
    BYTE *pixels;
};

static struct bitmap_data *bitmap_data_create( BitmapPixelFormat format, BitmapAlphaMode alpha,
        INT32 width, INT32 height, HRESULT *hr_out )
{
    struct bitmap_data *data;
    UINT32 plane_count = 0, total_size = 0;
    BitmapPlaneDescription planes[2];
    HRESULT hr;

    hr = validate_format_and_alpha( format, alpha );
    if (FAILED( hr ))
    {
        if (hr_out) *hr_out = hr;
        return NULL;
    }

    hr = compute_bitmap_layout( format, width, height, &plane_count, planes, &total_size );
    if (FAILED( hr ))
    {
        if (hr_out) *hr_out = hr;
        return NULL;
    }

    if (!(data = calloc( 1, sizeof(*data) )))
    {
        if (hr_out) *hr_out = E_OUTOFMEMORY;
        return NULL;
    }
    if (!(data->pixels = calloc( 1, total_size )))
    {
        free( data );
        if (hr_out) *hr_out = E_OUTOFMEMORY;
        return NULL;
    }

    data->ref = 1;
    InitializeSRWLock( &data->lock );
    data->format = format;
    data->alpha = alpha;
    data->width = width;
    data->height = height;
    data->plane_count = plane_count;
    memcpy( data->planes, planes, sizeof(planes) );
    data->size = total_size;

    if (hr_out) *hr_out = S_OK;
    return data;
}

static void bitmap_data_addref( struct bitmap_data *data )
{
    InterlockedIncrement( &data->ref );
}

static void bitmap_data_release( struct bitmap_data *data )
{
    if (!data) return;
    if (!InterlockedDecrement( &data->ref ))
    {
        free( data->pixels );
        free( data );
    }
}

/* ============================================================================
 * BitmapBuffer & BitmapBufferReference (IMemoryBufferReference + IMemoryBufferByteAccess)
 * ============================================================================ */

struct closed_handler_entry
{
    struct list entry;
    EventRegistrationToken token;
    membuf_closed_handler *handler;
};

struct bitmap_buffer;

struct bitmap_buffer_ref
{
    IMemoryBufferReference IMemoryBufferReference_iface;
    IMemoryBufferByteAccess IMemoryBufferByteAccess_iface;
    IClosable IClosable_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;

    struct bitmap_data *data;
    struct bitmap_buffer *owner;
    struct list owner_entry;
    BOOL in_owner_list;
    BOOL closed;
    SRWLOCK lock;
    INT64 next_token;
    struct list closed_handlers;
};

struct bitmap_buffer
{
    IBitmapBuffer IBitmapBuffer_iface;
    IMemoryBuffer IMemoryBuffer_iface;
    IClosable IClosable_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;

    SRWLOCK lock;
    BOOL closed;
    BitmapBufferAccessMode mode;
    struct bitmap_data *data;
    struct list refs;
};

static inline struct bitmap_buffer_ref *impl_from_IMemoryBufferReference( IMemoryBufferReference *iface )
{
    return CONTAINING_RECORD( iface, struct bitmap_buffer_ref, IMemoryBufferReference_iface );
}

static inline struct bitmap_buffer_ref *impl_from_IMemoryBufferByteAccess( IMemoryBufferByteAccess *iface )
{
    return CONTAINING_RECORD( iface, struct bitmap_buffer_ref, IMemoryBufferByteAccess_iface );
}

static inline struct bitmap_buffer_ref *ref_from_IAgileObject( IAgileObject *iface )
{
    return CONTAINING_RECORD( iface, struct bitmap_buffer_ref, IAgileObject_iface );
}

static BOOL try_addref( LONG *ref )
{
    LONG cur = *ref;
    while (cur > 0)
    {
        LONG prev = InterlockedCompareExchange( ref, cur + 1, cur );
        if (prev == cur) return TRUE;
        cur = prev;
    }
    return FALSE;
}

static void bitmap_buffer_ref_fire_closed( struct bitmap_buffer_ref *impl )
{
    struct list handlers = LIST_INIT( handlers );
    struct closed_handler_entry *entry, *next;
    BOOL should_fire = FALSE;

    AcquireSRWLockExclusive( &impl->lock );
    if (!impl->closed)
    {
        impl->closed = TRUE;
        should_fire = TRUE;
        list_move_tail( &handlers, &impl->closed_handlers );
    }
    ReleaseSRWLockExclusive( &impl->lock );

    if (should_fire && !list_empty( &handlers ))
    {
        IMemoryBufferReference_AddRef( &impl->IMemoryBufferReference_iface );
        LIST_FOR_EACH_ENTRY_SAFE( entry, next, &handlers, struct closed_handler_entry, entry )
        {
            list_remove( &entry->entry );
            entry->handler->lpVtbl->Invoke( entry->handler, &impl->IMemoryBufferReference_iface, NULL );
            entry->handler->lpVtbl->Release( entry->handler );
            free( entry );
        }
        IMemoryBufferReference_Release( &impl->IMemoryBufferReference_iface );
    }
}

static HRESULT WINAPI buf_ref_QueryInterface( IMemoryBufferReference *iface, REFIID iid, void **out )
{
    struct bitmap_buffer_ref *impl = impl_from_IMemoryBufferReference( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IReferenceTracker ))
        return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IMemoryBufferReference ))
    {
        *out = &impl->IMemoryBufferReference_iface;
        IMemoryBufferReference_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMemoryBufferByteAccess ))
    {
        *out = &impl->IMemoryBufferByteAccess_iface;
        IMemoryBufferByteAccess_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        IClosable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }

    return E_NOINTERFACE;
}

static ULONG WINAPI buf_ref_AddRef( IMemoryBufferReference *iface )
{
    struct bitmap_buffer_ref *impl = impl_from_IMemoryBufferReference( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI buf_ref_Release( IMemoryBufferReference *iface )
{
    struct bitmap_buffer_ref *impl = impl_from_IMemoryBufferReference( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        struct closed_handler_entry *entry, *next;

        if (impl->owner)
        {
            AcquireSRWLockExclusive( &impl->owner->lock );
            if (impl->in_owner_list)
            {
                list_remove( &impl->owner_entry );
                impl->in_owner_list = FALSE;
            }
            ReleaseSRWLockExclusive( &impl->owner->lock );
            IBitmapBuffer_Release( &impl->owner->IBitmapBuffer_iface );
            impl->owner = NULL;
        }

        LIST_FOR_EACH_ENTRY_SAFE( entry, next, &impl->closed_handlers, struct closed_handler_entry, entry )
        {
            list_remove( &entry->entry );
            entry->handler->lpVtbl->Release( entry->handler );
            free( entry );
        }

        bitmap_data_release( impl->data );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI buf_ref_GetIids( IMemoryBufferReference *iface, ULONG *iid_count, IID **iids )
{
    static const IID supported[] =
    {
        {0xfbc4dd29, 0x245b, 0x11e4, {0xaf, 0x98, 0x68, 0x94, 0x23, 0x26, 0x0c, 0xf8}}, /* IMemoryBufferReference */
        {0x30d5a829, 0x7fa4, 0x4026, {0x83, 0xbb, 0xd7, 0x5b, 0xae, 0x4e, 0xa9, 0x9e}}, /* IClosable */
    };

    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = ARRAY_SIZE(supported);
    if (!(*iids = CoTaskMemAlloc( sizeof(supported) ))) return E_OUTOFMEMORY;
    memcpy( *iids, supported, sizeof(supported) );
    return S_OK;
}

static HRESULT WINAPI buf_ref_GetRuntimeClassName( IMemoryBufferReference *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.Foundation.MemoryBufferReference";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI buf_ref_GetTrustLevel( IMemoryBufferReference *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI buf_ref_get_Capacity( IMemoryBufferReference *iface, UINT32 *value )
{
    struct bitmap_buffer_ref *impl = impl_from_IMemoryBufferReference( iface );
    BOOL is_closed;

    if (!value) return E_POINTER;

    AcquireSRWLockShared( &impl->lock );
    is_closed = impl->closed || !impl->data || (impl->owner && impl->owner->closed);
    *value = is_closed ? 0 : impl->data->size;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI buf_ref_add_Closed( IMemoryBufferReference *iface,
        membuf_closed_handler *handler, EventRegistrationToken *cookie )
{
    struct bitmap_buffer_ref *impl = impl_from_IMemoryBufferReference( iface );
    struct closed_handler_entry *entry;

    if (!cookie) return E_POINTER;
    cookie->value = 0;
    if (!handler) return E_INVALIDARG;

    if (!(entry = calloc( 1, sizeof(*entry) ))) return E_OUTOFMEMORY;
    entry->handler = handler;
    handler->lpVtbl->AddRef( handler );

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        handler->lpVtbl->Release( handler );
        free( entry );
        return S_OK;
    }
    entry->token.value = ++impl->next_token;
    list_add_tail( &impl->closed_handlers, &entry->entry );
    *cookie = entry->token;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI buf_ref_remove_Closed( IMemoryBufferReference *iface, EventRegistrationToken cookie )
{
    struct bitmap_buffer_ref *impl = impl_from_IMemoryBufferReference( iface );
    struct closed_handler_entry *entry, *next;
    membuf_closed_handler *removed = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    LIST_FOR_EACH_ENTRY_SAFE( entry, next, &impl->closed_handlers, struct closed_handler_entry, entry )
    {
        if (entry->token.value == cookie.value)
        {
            list_remove( &entry->entry );
            removed = entry->handler;
            free( entry );
            break;
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );

    if (removed) removed->lpVtbl->Release( removed );
    return S_OK;
}

static const struct IMemoryBufferReferenceVtbl buf_ref_vtbl =
{
    buf_ref_QueryInterface,
    buf_ref_AddRef,
    buf_ref_Release,
    buf_ref_GetIids,
    buf_ref_GetRuntimeClassName,
    buf_ref_GetTrustLevel,
    buf_ref_get_Capacity,
    buf_ref_add_Closed,
    buf_ref_remove_Closed,
};

static HRESULT WINAPI buf_ref_byte_access_QueryInterface( IMemoryBufferByteAccess *iface,
        REFIID iid, void **out )
{
    struct bitmap_buffer_ref *impl = impl_from_IMemoryBufferByteAccess( iface );
    return IMemoryBufferReference_QueryInterface( &impl->IMemoryBufferReference_iface, iid, out );
}

static ULONG WINAPI buf_ref_byte_access_AddRef( IMemoryBufferByteAccess *iface )
{
    struct bitmap_buffer_ref *impl = impl_from_IMemoryBufferByteAccess( iface );
    return IMemoryBufferReference_AddRef( &impl->IMemoryBufferReference_iface );
}

static ULONG WINAPI buf_ref_byte_access_Release( IMemoryBufferByteAccess *iface )
{
    struct bitmap_buffer_ref *impl = impl_from_IMemoryBufferByteAccess( iface );
    return IMemoryBufferReference_Release( &impl->IMemoryBufferReference_iface );
}

static HRESULT WINAPI buf_ref_byte_access_GetBuffer( IMemoryBufferByteAccess *iface,
        BYTE **value, UINT32 *capacity )
{
    struct bitmap_buffer_ref *impl = impl_from_IMemoryBufferByteAccess( iface );
    BOOL is_closed;

    if (!value || !capacity) return E_POINTER;

    AcquireSRWLockShared( &impl->lock );
    is_closed = impl->closed || !impl->data || (impl->owner && impl->owner->closed);
    if (is_closed)
    {
        *value = NULL;
        *capacity = 0;
    }
    else
    {
        *value = impl->data->pixels;
        *capacity = impl->data->size;
    }
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static const IMemoryBufferByteAccessVtbl buf_ref_byte_access_vtbl =
{
    buf_ref_byte_access_QueryInterface,
    buf_ref_byte_access_AddRef,
    buf_ref_byte_access_Release,
    buf_ref_byte_access_GetBuffer,
};

DEFINE_IINSPECTABLE( buf_ref_closable, IClosable, struct bitmap_buffer_ref, IMemoryBufferReference_iface )

static HRESULT WINAPI buf_ref_closable_Close( IClosable *iface )
{
    struct bitmap_buffer_ref *impl = impl_from_IClosable( iface );

    if (impl->owner)
    {
        AcquireSRWLockExclusive( &impl->owner->lock );
        if (impl->in_owner_list)
        {
            list_remove( &impl->owner_entry );
            impl->in_owner_list = FALSE;
        }
        ReleaseSRWLockExclusive( &impl->owner->lock );
    }

    bitmap_buffer_ref_fire_closed( impl );
    return S_OK;
}

static const struct IClosableVtbl buf_ref_closable_vtbl =
{
    buf_ref_closable_QueryInterface,
    buf_ref_closable_AddRef,
    buf_ref_closable_Release,
    buf_ref_closable_GetIids,
    buf_ref_closable_GetRuntimeClassName,
    buf_ref_closable_GetTrustLevel,
    buf_ref_closable_Close,
};

static HRESULT WINAPI buf_ref_agile_QueryInterface( IAgileObject *iface, REFIID iid, void **out )
{
    struct bitmap_buffer_ref *impl = ref_from_IAgileObject( iface );
    return IMemoryBufferReference_QueryInterface( &impl->IMemoryBufferReference_iface, iid, out );
}

static ULONG WINAPI buf_ref_agile_AddRef( IAgileObject *iface )
{
    struct bitmap_buffer_ref *impl = ref_from_IAgileObject( iface );
    return IMemoryBufferReference_AddRef( &impl->IMemoryBufferReference_iface );
}

static ULONG WINAPI buf_ref_agile_Release( IAgileObject *iface )
{
    struct bitmap_buffer_ref *impl = ref_from_IAgileObject( iface );
    return IMemoryBufferReference_Release( &impl->IMemoryBufferReference_iface );
}

static const struct IAgileObjectVtbl buf_ref_agile_vtbl =
{
    buf_ref_agile_QueryInterface,
    buf_ref_agile_AddRef,
    buf_ref_agile_Release,
};

/* ---- BitmapBuffer ---- */

static inline struct bitmap_buffer *impl_from_IBitmapBuffer( IBitmapBuffer *iface )
{
    return CONTAINING_RECORD( iface, struct bitmap_buffer, IBitmapBuffer_iface );
}

static inline struct bitmap_buffer *buf_from_IAgileObject( IAgileObject *iface )
{
    return CONTAINING_RECORD( iface, struct bitmap_buffer, IAgileObject_iface );
}

static HRESULT WINAPI bitmap_buffer_QueryInterface( IBitmapBuffer *iface, REFIID iid, void **out )
{
    struct bitmap_buffer *impl = impl_from_IBitmapBuffer( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IReferenceTracker ))
        return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IBitmapBuffer ))
    {
        *out = &impl->IBitmapBuffer_iface;
        IBitmapBuffer_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMemoryBuffer ))
    {
        *out = &impl->IMemoryBuffer_iface;
        IMemoryBuffer_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        IClosable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }

    return E_NOINTERFACE;
}

static ULONG WINAPI bitmap_buffer_AddRef( IBitmapBuffer *iface )
{
    struct bitmap_buffer *impl = impl_from_IBitmapBuffer( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI bitmap_buffer_Release( IBitmapBuffer *iface )
{
    struct bitmap_buffer *impl = impl_from_IBitmapBuffer( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        bitmap_data_release( impl->data );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI bitmap_buffer_GetIids( IBitmapBuffer *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] =
    {
        IID_IBitmapBuffer,
        IID_IMemoryBuffer,
        IID_IClosable,
    };

    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = ARRAY_SIZE(supported);
    if (!(*iids = CoTaskMemAlloc( sizeof(supported) ))) return E_OUTOFMEMORY;
    memcpy( *iids, supported, sizeof(supported) );
    return S_OK;
}

static HRESULT WINAPI bitmap_buffer_GetRuntimeClassName( IBitmapBuffer *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_BitmapBuffer,
                                wcslen( RuntimeClass_Windows_Graphics_Imaging_BitmapBuffer ),
                                class_name );
}

static HRESULT WINAPI bitmap_buffer_GetTrustLevel( IBitmapBuffer *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI bitmap_buffer_GetPlaneCount( IBitmapBuffer *iface, INT32 *value )
{
    struct bitmap_buffer *impl = impl_from_IBitmapBuffer( iface );
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
        hr = RO_E_CLOSED;
    else
        *value = (INT32)impl->data->plane_count;
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI bitmap_buffer_GetPlaneDescription( IBitmapBuffer *iface, INT32 index,
        BitmapPlaneDescription *value )
{
    struct bitmap_buffer *impl = impl_from_IBitmapBuffer( iface );
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
        hr = RO_E_CLOSED;
    else if (index < 0 || (UINT32)index >= impl->data->plane_count)
        hr = E_INVALIDARG;
    else
        *value = impl->data->planes[index];
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const struct IBitmapBufferVtbl bitmap_buffer_vtbl =
{
    bitmap_buffer_QueryInterface,
    bitmap_buffer_AddRef,
    bitmap_buffer_Release,
    bitmap_buffer_GetIids,
    bitmap_buffer_GetRuntimeClassName,
    bitmap_buffer_GetTrustLevel,
    bitmap_buffer_GetPlaneCount,
    bitmap_buffer_GetPlaneDescription,
};

DEFINE_IINSPECTABLE( bitmap_buffer_membuf, IMemoryBuffer, struct bitmap_buffer, IBitmapBuffer_iface )

static HRESULT WINAPI bitmap_buffer_membuf_CreateReference( IMemoryBuffer *iface,
        IMemoryBufferReference **reference )
{
    struct bitmap_buffer *impl = impl_from_IMemoryBuffer( iface );
    struct bitmap_buffer_ref *ref_obj;

    if (!reference) return E_POINTER;
    *reference = NULL;

    if (!(ref_obj = calloc( 1, sizeof(*ref_obj) ))) return E_OUTOFMEMORY;
    ref_obj->IMemoryBufferReference_iface.lpVtbl = &buf_ref_vtbl;
    ref_obj->IMemoryBufferByteAccess_iface.lpVtbl = &buf_ref_byte_access_vtbl;
    ref_obj->IClosable_iface.lpVtbl = &buf_ref_closable_vtbl;
    ref_obj->IAgileObject_iface.lpVtbl = &buf_ref_agile_vtbl;
    ref_obj->ref = 1;
    InitializeSRWLock( &ref_obj->lock );
    list_init( &ref_obj->closed_handlers );

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed || !impl->data)
    {
        ref_obj->closed = TRUE;
    }
    else
    {
        ref_obj->data = impl->data;
        bitmap_data_addref( ref_obj->data );
        ref_obj->owner = impl;
        IBitmapBuffer_AddRef( &impl->IBitmapBuffer_iface );
        list_add_tail( &impl->refs, &ref_obj->owner_entry );
        ref_obj->in_owner_list = TRUE;
    }
    ReleaseSRWLockExclusive( &impl->lock );

    *reference = &ref_obj->IMemoryBufferReference_iface;
    return S_OK;
}

static const struct IMemoryBufferVtbl bitmap_buffer_membuf_vtbl =
{
    bitmap_buffer_membuf_QueryInterface,
    bitmap_buffer_membuf_AddRef,
    bitmap_buffer_membuf_Release,
    bitmap_buffer_membuf_GetIids,
    bitmap_buffer_membuf_GetRuntimeClassName,
    bitmap_buffer_membuf_GetTrustLevel,
    bitmap_buffer_membuf_CreateReference,
};

DEFINE_IINSPECTABLE_( bitmap_buffer_closable, IClosable, struct bitmap_buffer,
                      buf_impl_from_IClosable, IClosable_iface, &impl->IBitmapBuffer_iface )

static HRESULT WINAPI bitmap_buffer_closable_Close( IClosable *iface )
{
    struct bitmap_buffer *impl = buf_impl_from_IClosable( iface );
    struct bitmap_buffer_ref *r, *next;
    struct bitmap_buffer_ref **snapshot = NULL;
    struct bitmap_data *old_data = NULL;
    size_t count = 0, i = 0;

    AcquireSRWLockExclusive( &impl->lock );
    if (!impl->closed)
    {
        impl->closed = TRUE;
        old_data = impl->data;
        impl->data = NULL;
        count = list_count( &impl->refs );
        if (count && (snapshot = calloc( count, sizeof(*snapshot) )))
        {
            LIST_FOR_EACH_ENTRY_SAFE( r, next, &impl->refs, struct bitmap_buffer_ref, owner_entry )
            {
                list_remove( &r->owner_entry );
                r->in_owner_list = FALSE;
                if (try_addref( &r->ref ))
                    snapshot[i++] = r;
            }
        }
        else
        {
            LIST_FOR_EACH_ENTRY_SAFE( r, next, &impl->refs, struct bitmap_buffer_ref, owner_entry )
            {
                list_remove( &r->owner_entry );
                r->in_owner_list = FALSE;
            }
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );

    for (count = 0; count < i; count++)
    {
        bitmap_buffer_ref_fire_closed( snapshot[count] );
        IMemoryBufferReference_Release( &snapshot[count]->IMemoryBufferReference_iface );
    }
    free( snapshot );
    bitmap_data_release( old_data );
    return S_OK;
}

static const struct IClosableVtbl bitmap_buffer_closable_vtbl =
{
    bitmap_buffer_closable_QueryInterface,
    bitmap_buffer_closable_AddRef,
    bitmap_buffer_closable_Release,
    bitmap_buffer_closable_GetIids,
    bitmap_buffer_closable_GetRuntimeClassName,
    bitmap_buffer_closable_GetTrustLevel,
    bitmap_buffer_closable_Close,
};

static HRESULT WINAPI bitmap_buffer_agile_QueryInterface( IAgileObject *iface, REFIID iid, void **out )
{
    struct bitmap_buffer *impl = buf_from_IAgileObject( iface );
    return IBitmapBuffer_QueryInterface( &impl->IBitmapBuffer_iface, iid, out );
}

static ULONG WINAPI bitmap_buffer_agile_AddRef( IAgileObject *iface )
{
    struct bitmap_buffer *impl = buf_from_IAgileObject( iface );
    return IBitmapBuffer_AddRef( &impl->IBitmapBuffer_iface );
}

static ULONG WINAPI bitmap_buffer_agile_Release( IAgileObject *iface )
{
    struct bitmap_buffer *impl = buf_from_IAgileObject( iface );
    return IBitmapBuffer_Release( &impl->IBitmapBuffer_iface );
}

static const struct IAgileObjectVtbl bitmap_buffer_agile_vtbl =
{
    bitmap_buffer_agile_QueryInterface,
    bitmap_buffer_agile_AddRef,
    bitmap_buffer_agile_Release,
};

static HRESULT create_bitmap_buffer( struct bitmap_data *data, BitmapBufferAccessMode mode,
        IBitmapBuffer **out )
{
    struct bitmap_buffer *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IBitmapBuffer_iface.lpVtbl = &bitmap_buffer_vtbl;
    impl->IMemoryBuffer_iface.lpVtbl = &bitmap_buffer_membuf_vtbl;
    impl->IClosable_iface.lpVtbl = &bitmap_buffer_closable_vtbl;
    impl->IAgileObject_iface.lpVtbl = &bitmap_buffer_agile_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->mode = mode;
    impl->data = data;
    bitmap_data_addref( data );
    list_init( &impl->refs );

    *out = &impl->IBitmapBuffer_iface;
    return S_OK;
}

/* ============================================================================
 * Windows.Graphics.Imaging.SoftwareBitmap
 * ============================================================================ */

struct software_bitmap
{
    ISoftwareBitmap ISoftwareBitmap_iface;
    IClosable IClosable_iface;
    ISoftwareBitmapNative ISoftwareBitmapNative_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;

    SRWLOCK lock;
    BOOL closed;
    BOOL is_read_only;
    DOUBLE dpi_x;
    DOUBLE dpi_y;
    struct bitmap_data *data;
};

static inline struct software_bitmap *impl_from_ISoftwareBitmap( ISoftwareBitmap *iface )
{
    return CONTAINING_RECORD( iface, struct software_bitmap, ISoftwareBitmap_iface );
}

static inline struct software_bitmap *sb_from_IAgileObject( IAgileObject *iface )
{
    return CONTAINING_RECORD( iface, struct software_bitmap, IAgileObject_iface );
}

static HRESULT create_software_bitmap_from_data( struct bitmap_data *data, BOOL is_read_only,
        DOUBLE dpi_x, DOUBLE dpi_y, ISoftwareBitmap **out );

static HRESULT WINAPI software_bitmap_QueryInterface( ISoftwareBitmap *iface, REFIID iid, void **out )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IReferenceTracker ))
        return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_ISoftwareBitmap ))
    {
        *out = &impl->ISoftwareBitmap_iface;
        ISoftwareBitmap_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        IClosable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ISoftwareBitmapNative ))
    {
        *out = &impl->ISoftwareBitmapNative_iface;
        ISoftwareBitmapNative_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }

    return E_NOINTERFACE;
}

static ULONG WINAPI software_bitmap_AddRef( ISoftwareBitmap *iface )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI software_bitmap_Release( ISoftwareBitmap *iface )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        bitmap_data_release( impl->data );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI software_bitmap_GetIids( ISoftwareBitmap *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] =
    {
        IID_ISoftwareBitmap,
        IID_IClosable,
    };

    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = ARRAY_SIZE(supported);
    if (!(*iids = CoTaskMemAlloc( sizeof(supported) ))) return E_OUTOFMEMORY;
    memcpy( *iids, supported, sizeof(supported) );
    return S_OK;
}

static HRESULT WINAPI software_bitmap_GetRuntimeClassName( ISoftwareBitmap *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_SoftwareBitmap,
                                wcslen( RuntimeClass_Windows_Graphics_Imaging_SoftwareBitmap ),
                                class_name );
}

static HRESULT WINAPI software_bitmap_GetTrustLevel( ISoftwareBitmap *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI software_bitmap_get_BitmapPixelFormat( ISoftwareBitmap *iface,
        BitmapPixelFormat *value )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
        hr = RO_E_CLOSED;
    else
        *value = impl->data->format;
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI software_bitmap_get_BitmapAlphaMode( ISoftwareBitmap *iface,
        BitmapAlphaMode *value )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
        hr = RO_E_CLOSED;
    else
        *value = impl->data->alpha;
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI software_bitmap_get_PixelWidth( ISoftwareBitmap *iface, INT32 *value )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
        hr = RO_E_CLOSED;
    else
        *value = impl->data->width;
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI software_bitmap_get_PixelHeight( ISoftwareBitmap *iface, INT32 *value )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
        hr = RO_E_CLOSED;
    else
        *value = impl->data->height;
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI software_bitmap_get_IsReadOnly( ISoftwareBitmap *iface, boolean *value )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
        hr = RO_E_CLOSED;
    else
        *value = impl->is_read_only ? TRUE : FALSE;
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI software_bitmap_put_DpiX( ISoftwareBitmap *iface, DOUBLE value )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    HRESULT hr = S_OK;

    if (isnan( value ) || value <= 0.0) return E_INVALIDARG;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed || !impl->data)
        hr = RO_E_CLOSED;
    else if (impl->is_read_only)
        hr = E_ACCESSDENIED;
    else
        impl->dpi_x = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI software_bitmap_get_DpiX( ISoftwareBitmap *iface, DOUBLE *value )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
        hr = RO_E_CLOSED;
    else
        *value = impl->dpi_x;
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI software_bitmap_put_DpiY( ISoftwareBitmap *iface, DOUBLE value )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    HRESULT hr = S_OK;

    if (isnan( value ) || value <= 0.0) return E_INVALIDARG;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed || !impl->data)
        hr = RO_E_CLOSED;
    else if (impl->is_read_only)
        hr = E_ACCESSDENIED;
    else
        impl->dpi_y = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI software_bitmap_get_DpiY( ISoftwareBitmap *iface, DOUBLE *value )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
        hr = RO_E_CLOSED;
    else
        *value = impl->dpi_y;
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI software_bitmap_LockBuffer( ISoftwareBitmap *iface,
        BitmapBufferAccessMode mode, IBitmapBuffer **value )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    struct bitmap_data *data = NULL;
    HRESULT hr;

    TRACE( "iface %p, mode %d, value %p.\n", iface, mode, value );

    if (!value) return E_POINTER;
    *value = NULL;

    if (mode != BitmapBufferAccessMode_Read &&
        mode != BitmapBufferAccessMode_ReadWrite &&
        mode != BitmapBufferAccessMode_Write)
        return E_INVALIDARG;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
    {
        ReleaseSRWLockShared( &impl->lock );
        return RO_E_CLOSED;
    }
    if (impl->is_read_only && mode != BitmapBufferAccessMode_Read)
    {
        ReleaseSRWLockShared( &impl->lock );
        return E_ACCESSDENIED;
    }
    data = impl->data;
    bitmap_data_addref( data );
    ReleaseSRWLockShared( &impl->lock );

    hr = create_bitmap_buffer( data, mode, value );
    bitmap_data_release( data );
    return hr;
}

static HRESULT read_software_bitmap_pixels( ISoftwareBitmap *bitmap,
        BitmapPixelFormat *format, BitmapAlphaMode *alpha,
        INT32 *width, INT32 *height, DOUBLE *dpi_x, DOUBLE *dpi_y,
        BYTE **pixels_out, UINT32 *size_out )
{
    IBitmapBuffer *buf = NULL;
    IMemoryBuffer *membuf = NULL;
    IMemoryBufferReference *memref = NULL;
    IMemoryBufferByteAccess *access = NULL;
    BYTE *src_ptr = NULL;
    UINT32 cap = 0;
    HRESULT hr;

    hr = ISoftwareBitmap_get_BitmapPixelFormat( bitmap, format );
    if (FAILED( hr )) return hr;
    hr = ISoftwareBitmap_get_BitmapAlphaMode( bitmap, alpha );
    if (FAILED( hr )) return hr;
    hr = ISoftwareBitmap_get_PixelWidth( bitmap, width );
    if (FAILED( hr )) return hr;
    hr = ISoftwareBitmap_get_PixelHeight( bitmap, height );
    if (FAILED( hr )) return hr;
    hr = ISoftwareBitmap_get_DpiX( bitmap, dpi_x );
    if (FAILED( hr )) return hr;
    hr = ISoftwareBitmap_get_DpiY( bitmap, dpi_y );
    if (FAILED( hr )) return hr;

    hr = ISoftwareBitmap_LockBuffer( bitmap, BitmapBufferAccessMode_Read, &buf );
    if (FAILED( hr )) return hr;

    hr = IBitmapBuffer_QueryInterface( buf, &IID_IMemoryBuffer, (void **)&membuf );
    if (SUCCEEDED( hr ))
        hr = IMemoryBuffer_CreateReference( membuf, &memref );
    if (SUCCEEDED( hr ))
        hr = IMemoryBufferReference_QueryInterface( memref, &IID_IMemoryBufferByteAccess, (void **)&access );
    if (SUCCEEDED( hr ))
        hr = IMemoryBufferByteAccess_GetBuffer( access, &src_ptr, &cap );

    if (SUCCEEDED( hr ))
    {
        if (!src_ptr || !cap)
        {
            hr = E_FAIL;
        }
        else if (!(*pixels_out = malloc( cap )))
        {
            hr = E_OUTOFMEMORY;
        }
        else
        {
            memcpy( *pixels_out, src_ptr, cap );
            *size_out = cap;
        }
    }

    if (access) IMemoryBufferByteAccess_Release( access );
    if (memref)
    {
        IClosable *closable;
        if (SUCCEEDED( IMemoryBufferReference_QueryInterface( memref, &IID_IClosable, (void **)&closable ) ))
        {
            IClosable_Close( closable );
            IClosable_Release( closable );
        }
        IMemoryBufferReference_Release( memref );
    }
    if (membuf) IMemoryBuffer_Release( membuf );
    if (buf)
    {
        IClosable *closable;
        if (SUCCEEDED( IBitmapBuffer_QueryInterface( buf, &IID_IClosable, (void **)&closable ) ))
        {
            IClosable_Close( closable );
            IClosable_Release( closable );
        }
        IBitmapBuffer_Release( buf );
    }
    return hr;
}

static HRESULT WINAPI software_bitmap_CopyTo( ISoftwareBitmap *iface, ISoftwareBitmap *bitmap )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    struct bitmap_data *data = NULL;
    BitmapPixelFormat dst_fmt;
    BitmapAlphaMode dst_alpha;
    INT32 dst_w, dst_h;
    boolean dst_ro = FALSE;
    IBitmapBuffer *dst_buf = NULL;
    IMemoryBuffer *dst_membuf = NULL;
    IMemoryBufferReference *dst_ref = NULL;
    IMemoryBufferByteAccess *dst_access = NULL;
    BYTE *dst_ptr = NULL;
    UINT32 dst_cap = 0;
    HRESULT hr;

    TRACE( "iface %p, bitmap %p.\n", iface, bitmap );

    if (!bitmap) return E_INVALIDARG;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
    {
        ReleaseSRWLockShared( &impl->lock );
        return RO_E_CLOSED;
    }
    data = impl->data;
    bitmap_data_addref( data );
    ReleaseSRWLockShared( &impl->lock );

    hr = ISoftwareBitmap_get_IsReadOnly( bitmap, &dst_ro );
    if (FAILED( hr )) goto done;
    if (dst_ro) { hr = E_ACCESSDENIED; goto done; }

    hr = ISoftwareBitmap_get_BitmapPixelFormat( bitmap, &dst_fmt );
    if (FAILED( hr )) goto done;
    hr = ISoftwareBitmap_get_BitmapAlphaMode( bitmap, &dst_alpha );
    if (FAILED( hr )) goto done;
    hr = ISoftwareBitmap_get_PixelWidth( bitmap, &dst_w );
    if (FAILED( hr )) goto done;
    hr = ISoftwareBitmap_get_PixelHeight( bitmap, &dst_h );
    if (FAILED( hr )) goto done;

    if (dst_fmt != data->format || dst_alpha != data->alpha ||
        dst_w != data->width || dst_h != data->height)
    {
        hr = E_INVALIDARG;
        goto done;
    }

    hr = ISoftwareBitmap_LockBuffer( bitmap, BitmapBufferAccessMode_Write, &dst_buf );
    if (FAILED( hr )) goto done;
    hr = IBitmapBuffer_QueryInterface( dst_buf, &IID_IMemoryBuffer, (void **)&dst_membuf );
    if (FAILED( hr )) goto done;
    hr = IMemoryBuffer_CreateReference( dst_membuf, &dst_ref );
    if (FAILED( hr )) goto done;
    hr = IMemoryBufferReference_QueryInterface( dst_ref, &IID_IMemoryBufferByteAccess, (void **)&dst_access );
    if (FAILED( hr )) goto done;
    hr = IMemoryBufferByteAccess_GetBuffer( dst_access, &dst_ptr, &dst_cap );
    if (FAILED( hr )) goto done;

    if (!dst_ptr || dst_cap < data->size)
    {
        hr = E_INVALIDARG;
        goto done;
    }

    AcquireSRWLockShared( &data->lock );
    memcpy( dst_ptr, data->pixels, data->size );
    ReleaseSRWLockShared( &data->lock );
    hr = S_OK;

done:
    if (dst_access) IMemoryBufferByteAccess_Release( dst_access );
    if (dst_ref)
    {
        IClosable *c;
        if (SUCCEEDED( IMemoryBufferReference_QueryInterface( dst_ref, &IID_IClosable, (void **)&c ) ))
        {
            IClosable_Close( c );
            IClosable_Release( c );
        }
        IMemoryBufferReference_Release( dst_ref );
    }
    if (dst_membuf) IMemoryBuffer_Release( dst_membuf );
    if (dst_buf)
    {
        IClosable *c;
        if (SUCCEEDED( IBitmapBuffer_QueryInterface( dst_buf, &IID_IClosable, (void **)&c ) ))
        {
            IClosable_Close( c );
            IClosable_Release( c );
        }
        IBitmapBuffer_Release( dst_buf );
    }
    bitmap_data_release( data );
    return hr;
}

static HRESULT WINAPI software_bitmap_CopyFromBuffer( ISoftwareBitmap *iface, IBuffer *buffer )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    struct bitmap_data *data = NULL;
    IBufferByteAccess *access = NULL;
    BYTE *src_ptr = NULL;
    UINT32 length = 0;
    HRESULT hr;

    TRACE( "iface %p, buffer %p.\n", iface, buffer );

    if (!buffer) return E_INVALIDARG;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
    {
        ReleaseSRWLockShared( &impl->lock );
        return RO_E_CLOSED;
    }
    if (impl->is_read_only)
    {
        ReleaseSRWLockShared( &impl->lock );
        return E_ACCESSDENIED;
    }
    data = impl->data;
    bitmap_data_addref( data );
    ReleaseSRWLockShared( &impl->lock );

    hr = IBuffer_get_Length( buffer, &length );
    if (FAILED( hr )) goto done;
    if (length < data->size)
    {
        hr = E_INVALIDARG;
        goto done;
    }

    hr = IBuffer_QueryInterface( buffer, &IID_IBufferByteAccess, (void **)&access );
    if (FAILED( hr )) goto done;
    hr = IBufferByteAccess_Buffer( access, &src_ptr );
    if (FAILED( hr )) goto done;
    if (!src_ptr)
    {
        hr = E_INVALIDARG;
        goto done;
    }

    AcquireSRWLockExclusive( &data->lock );
    memcpy( data->pixels, src_ptr, data->size );
    ReleaseSRWLockExclusive( &data->lock );
    hr = S_OK;

done:
    if (access) IBufferByteAccess_Release( access );
    bitmap_data_release( data );
    return hr;
}

static HRESULT WINAPI software_bitmap_CopyToBuffer( ISoftwareBitmap *iface, IBuffer *buffer )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    struct bitmap_data *data = NULL;
    IBufferByteAccess *access = NULL;
    BYTE *dst_ptr = NULL;
    UINT32 capacity = 0;
    HRESULT hr;

    TRACE( "iface %p, buffer %p.\n", iface, buffer );

    if (!buffer) return E_INVALIDARG;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
    {
        ReleaseSRWLockShared( &impl->lock );
        return RO_E_CLOSED;
    }
    data = impl->data;
    bitmap_data_addref( data );
    ReleaseSRWLockShared( &impl->lock );

    hr = IBuffer_get_Capacity( buffer, &capacity );
    if (FAILED( hr )) goto done;
    if (capacity < data->size)
    {
        hr = E_INVALIDARG;
        goto done;
    }

    hr = IBuffer_QueryInterface( buffer, &IID_IBufferByteAccess, (void **)&access );
    if (FAILED( hr )) goto done;
    hr = IBufferByteAccess_Buffer( access, &dst_ptr );
    if (FAILED( hr )) goto done;
    if (!dst_ptr)
    {
        hr = E_INVALIDARG;
        goto done;
    }

    AcquireSRWLockShared( &data->lock );
    memcpy( dst_ptr, data->pixels, data->size );
    ReleaseSRWLockShared( &data->lock );

    hr = IBuffer_put_Length( buffer, data->size );

done:
    if (access) IBufferByteAccess_Release( access );
    bitmap_data_release( data );
    return hr;
}

static HRESULT WINAPI software_bitmap_GetReadOnlyView( ISoftwareBitmap *iface, ISoftwareBitmap **value )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmap( iface );
    struct bitmap_data *data = NULL;
    DOUBLE dpi_x, dpi_y;
    HRESULT hr;

    TRACE( "iface %p, value %p.\n", iface, value );

    if (!value) return E_POINTER;
    *value = NULL;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
    {
        ReleaseSRWLockShared( &impl->lock );
        return RO_E_CLOSED;
    }
    data = impl->data;
    bitmap_data_addref( data );
    dpi_x = impl->dpi_x;
    dpi_y = impl->dpi_y;
    ReleaseSRWLockShared( &impl->lock );

    hr = create_software_bitmap_from_data( data, TRUE, dpi_x, dpi_y, value );
    bitmap_data_release( data );
    return hr;
}

static const struct ISoftwareBitmapVtbl software_bitmap_vtbl =
{
    software_bitmap_QueryInterface,
    software_bitmap_AddRef,
    software_bitmap_Release,
    software_bitmap_GetIids,
    software_bitmap_GetRuntimeClassName,
    software_bitmap_GetTrustLevel,
    software_bitmap_get_BitmapPixelFormat,
    software_bitmap_get_BitmapAlphaMode,
    software_bitmap_get_PixelWidth,
    software_bitmap_get_PixelHeight,
    software_bitmap_get_IsReadOnly,
    software_bitmap_put_DpiX,
    software_bitmap_get_DpiX,
    software_bitmap_put_DpiY,
    software_bitmap_get_DpiY,
    software_bitmap_LockBuffer,
    software_bitmap_CopyTo,
    software_bitmap_CopyFromBuffer,
    software_bitmap_CopyToBuffer,
    software_bitmap_GetReadOnlyView,
};

DEFINE_IINSPECTABLE_( software_bitmap_closable, IClosable, struct software_bitmap,
                      sb_impl_from_IClosable, IClosable_iface, &impl->ISoftwareBitmap_iface )

static HRESULT WINAPI software_bitmap_closable_Close( IClosable *iface )
{
    struct software_bitmap *impl = sb_impl_from_IClosable( iface );
    struct bitmap_data *old_data = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    if (!impl->closed)
    {
        impl->closed = TRUE;
        old_data = impl->data;
        impl->data = NULL;
    }
    ReleaseSRWLockExclusive( &impl->lock );

    bitmap_data_release( old_data );
    return S_OK;
}

static const struct IClosableVtbl software_bitmap_closable_vtbl =
{
    software_bitmap_closable_QueryInterface,
    software_bitmap_closable_AddRef,
    software_bitmap_closable_Release,
    software_bitmap_closable_GetIids,
    software_bitmap_closable_GetRuntimeClassName,
    software_bitmap_closable_GetTrustLevel,
    software_bitmap_closable_Close,
};

DEFINE_IINSPECTABLE( software_bitmap_native, ISoftwareBitmapNative, struct software_bitmap,
                     ISoftwareBitmap_iface )

static HRESULT WINAPI software_bitmap_native_GetData( ISoftwareBitmapNative *iface,
        REFIID riid, void **ppv )
{
    struct software_bitmap *impl = impl_from_ISoftwareBitmapNative( iface );
    struct bitmap_data *data = NULL;
    DOUBLE dpi_x, dpi_y;
    WICPixelFormatGUID wic_fmt;
    IWICImagingFactory *wic_factory = NULL;
    IWICBitmap *wic_bitmap = NULL;
    HRESULT hr;

    TRACE( "iface %p, riid %s, ppv %p.\n", iface, debugstr_guid( riid ), ppv );

    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!riid) return E_INVALIDARG;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || !impl->data)
    {
        ReleaseSRWLockShared( &impl->lock );
        return RO_E_CLOSED;
    }
    data = impl->data;
    bitmap_data_addref( data );
    dpi_x = impl->dpi_x;
    dpi_y = impl->dpi_y;
    ReleaseSRWLockShared( &impl->lock );

    if (!IsEqualGUID( riid, &IID_IWICBitmap ) &&
        !IsEqualGUID( riid, &IID_IWICBitmapSource ) &&
        !IsEqualGUID( riid, &IID_IUnknown ))
    {
        bitmap_data_release( data );
        return E_NOINTERFACE;
    }

    if (!bitmap_format_to_wic_format( data->format, data->alpha, &wic_fmt ))
    {
        bitmap_data_release( data );
        return E_NOINTERFACE;
    }

    hr = WICCreateImagingFactory_Proxy( WINCODEC_SDK_VERSION, &wic_factory );
    if (FAILED( hr ))
    {
        bitmap_data_release( data );
        return hr;
    }

    AcquireSRWLockShared( &data->lock );
    hr = IWICImagingFactory_CreateBitmapFromMemory( wic_factory,
                                                    (UINT)data->width, (UINT)data->height,
                                                    &wic_fmt,
                                                    (UINT)data->planes[0].Stride,
                                                    data->size, data->pixels,
                                                    &wic_bitmap );
    ReleaseSRWLockShared( &data->lock );
    IWICImagingFactory_Release( wic_factory );
    bitmap_data_release( data );

    if (FAILED( hr )) return hr;

    IWICBitmap_SetResolution( wic_bitmap, dpi_x, dpi_y );
    hr = IWICBitmap_QueryInterface( wic_bitmap, riid, ppv );
    IWICBitmap_Release( wic_bitmap );
    return hr;
}

static const ISoftwareBitmapNativeVtbl software_bitmap_native_vtbl =
{
    software_bitmap_native_QueryInterface,
    software_bitmap_native_AddRef,
    software_bitmap_native_Release,
    software_bitmap_native_GetIids,
    software_bitmap_native_GetRuntimeClassName,
    software_bitmap_native_GetTrustLevel,
    software_bitmap_native_GetData,
};

static HRESULT WINAPI software_bitmap_agile_QueryInterface( IAgileObject *iface, REFIID iid, void **out )
{
    struct software_bitmap *impl = sb_from_IAgileObject( iface );
    return ISoftwareBitmap_QueryInterface( &impl->ISoftwareBitmap_iface, iid, out );
}

static ULONG WINAPI software_bitmap_agile_AddRef( IAgileObject *iface )
{
    struct software_bitmap *impl = sb_from_IAgileObject( iface );
    return ISoftwareBitmap_AddRef( &impl->ISoftwareBitmap_iface );
}

static ULONG WINAPI software_bitmap_agile_Release( IAgileObject *iface )
{
    struct software_bitmap *impl = sb_from_IAgileObject( iface );
    return ISoftwareBitmap_Release( &impl->ISoftwareBitmap_iface );
}

static const struct IAgileObjectVtbl software_bitmap_agile_vtbl =
{
    software_bitmap_agile_QueryInterface,
    software_bitmap_agile_AddRef,
    software_bitmap_agile_Release,
};

static HRESULT create_software_bitmap_from_data( struct bitmap_data *data, BOOL is_read_only,
        DOUBLE dpi_x, DOUBLE dpi_y, ISoftwareBitmap **out )
{
    struct software_bitmap *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ISoftwareBitmap_iface.lpVtbl = &software_bitmap_vtbl;
    impl->IClosable_iface.lpVtbl = &software_bitmap_closable_vtbl;
    impl->ISoftwareBitmapNative_iface.lpVtbl = &software_bitmap_native_vtbl;
    impl->IAgileObject_iface.lpVtbl = &software_bitmap_agile_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->is_read_only = is_read_only;
    impl->dpi_x = dpi_x;
    impl->dpi_y = dpi_y;
    impl->data = data;
    bitmap_data_addref( data );

    *out = &impl->ISoftwareBitmap_iface;
    return S_OK;
}

static HRESULT create_software_bitmap( BitmapPixelFormat format, INT32 width, INT32 height,
        BitmapAlphaMode alpha, BOOL is_read_only, DOUBLE dpi_x, DOUBLE dpi_y,
        ISoftwareBitmap **out )
{
    struct bitmap_data *data;
    HRESULT hr;

    data = bitmap_data_create( format, alpha, width, height, &hr );
    if (!data) return hr;

    hr = create_software_bitmap_from_data( data, is_read_only, dpi_x, dpi_y, out );
    bitmap_data_release( data );
    return hr;
}

/* ============================================================================
 * SoftwareBitmap Activation Factory
 * ============================================================================ */

struct software_bitmap_statics
{
    IActivationFactory IActivationFactory_iface;
    ISoftwareBitmapFactory ISoftwareBitmapFactory_iface;
    ISoftwareBitmapStatics ISoftwareBitmapStatics_iface;
    ISoftwareBitmapNativeFactory ISoftwareBitmapNativeFactory_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
};

static inline struct software_bitmap_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct software_bitmap_statics, IActivationFactory_iface );
}

static inline struct software_bitmap_statics *statics_from_IAgileObject( IAgileObject *iface )
{
    return CONTAINING_RECORD( iface, struct software_bitmap_statics, IAgileObject_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct software_bitmap_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IReferenceTracker ))
        return E_NOINTERFACE;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ISoftwareBitmapFactory ))
    {
        *out = &impl->ISoftwareBitmapFactory_iface;
        ISoftwareBitmapFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ISoftwareBitmapStatics ))
    {
        *out = &impl->ISoftwareBitmapStatics_iface;
        ISoftwareBitmapStatics_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ISoftwareBitmapNativeFactory ))
    {
        *out = &impl->ISoftwareBitmapNativeFactory_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }

    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct software_bitmap_statics *impl = impl_from_IActivationFactory( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct software_bitmap_statics *impl = impl_from_IActivationFactory( iface );
    return InterlockedDecrement( &impl->ref );
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] =
    {
        IID_IActivationFactory,
        IID_ISoftwareBitmapFactory,
        IID_ISoftwareBitmapStatics,
        IID_ISoftwareBitmapNativeFactory,
    };

    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = ARRAY_SIZE(supported);
    if (!(*iids = CoTaskMemAlloc( sizeof(supported) ))) return E_OUTOFMEMORY;
    memcpy( *iids, supported, sizeof(supported) );
    return S_OK;
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    *class_name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (!instance) return E_POINTER;
    *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( sb_factory, ISoftwareBitmapFactory, struct software_bitmap_statics,
                     IActivationFactory_iface )

static HRESULT WINAPI sb_factory_Create( ISoftwareBitmapFactory *iface,
        BitmapPixelFormat format, INT32 width, INT32 height, ISoftwareBitmap **value )
{
    BitmapAlphaMode alpha;
    HRESULT hr;

    TRACE( "iface %p, format %d, width %d, height %d, value %p.\n",
           iface, format, width, height, value );

    if (!value) return E_POINTER;
    *value = NULL;

    hr = get_default_alpha_mode( format, &alpha );
    if (FAILED( hr )) return hr;

    return create_software_bitmap( format, width, height, alpha, FALSE, 96.0, 96.0, value );
}

static HRESULT WINAPI sb_factory_CreateWithAlpha( ISoftwareBitmapFactory *iface,
        BitmapPixelFormat format, INT32 width, INT32 height, BitmapAlphaMode alpha,
        ISoftwareBitmap **value )
{
    TRACE( "iface %p, format %d, width %d, height %d, alpha %d, value %p.\n",
           iface, format, width, height, alpha, value );

    if (!value) return E_POINTER;
    *value = NULL;

    return create_software_bitmap( format, width, height, alpha, FALSE, 96.0, 96.0, value );
}

static const struct ISoftwareBitmapFactoryVtbl sb_factory_vtbl =
{
    sb_factory_QueryInterface,
    sb_factory_AddRef,
    sb_factory_Release,
    sb_factory_GetIids,
    sb_factory_GetRuntimeClassName,
    sb_factory_GetTrustLevel,
    sb_factory_Create,
    sb_factory_CreateWithAlpha,
};

DEFINE_IINSPECTABLE( sb_statics, ISoftwareBitmapStatics, struct software_bitmap_statics,
                     IActivationFactory_iface )

static HRESULT WINAPI sb_statics_Copy( ISoftwareBitmapStatics *iface,
        ISoftwareBitmap *source, ISoftwareBitmap **value )
{
    BitmapPixelFormat format;
    BitmapAlphaMode alpha;
    INT32 width, height;
    DOUBLE dpi_x, dpi_y;
    BYTE *pixels = NULL;
    UINT32 size = 0;
    ISoftwareBitmap *dst = NULL;
    struct software_bitmap *dst_impl;
    HRESULT hr;

    TRACE( "iface %p, source %p, value %p.\n", iface, source, value );

    if (!value) return E_POINTER;
    *value = NULL;
    if (!source) return E_INVALIDARG;

    hr = read_software_bitmap_pixels( source, &format, &alpha, &width, &height,
                                      &dpi_x, &dpi_y, &pixels, &size );
    if (FAILED( hr )) return hr;

    hr = create_software_bitmap( format, width, height, alpha, FALSE, dpi_x, dpi_y, &dst );
    if (SUCCEEDED( hr ))
    {
        dst_impl = impl_from_ISoftwareBitmap( dst );
        if (size < dst_impl->data->size)
        {
            ISoftwareBitmap_Release( dst );
            hr = E_INVALIDARG;
        }
        else
        {
            memcpy( dst_impl->data->pixels, pixels, dst_impl->data->size );
            *value = dst;
        }
    }

    free( pixels );
    return hr;
}

static HRESULT WINAPI sb_statics_ConvertWithAlpha( ISoftwareBitmapStatics *iface,
        ISoftwareBitmap *source, BitmapPixelFormat format, BitmapAlphaMode alpha,
        ISoftwareBitmap **value )
{
    BitmapPixelFormat src_fmt;
    BitmapAlphaMode src_alpha;
    INT32 width, height;
    DOUBLE dpi_x, dpi_y;
    BYTE *src_pixels = NULL;
    UINT32 src_size = 0;
    ISoftwareBitmap *dst = NULL;
    struct software_bitmap *dst_impl;
    HRESULT hr;

    TRACE( "iface %p, source %p, format %d, alpha %d, value %p.\n",
           iface, source, format, alpha, value );

    if (!value) return E_POINTER;
    *value = NULL;
    if (!source) return E_INVALIDARG;

    hr = validate_format_and_alpha( format, alpha );
    if (FAILED( hr )) return hr;

    hr = read_software_bitmap_pixels( source, &src_fmt, &src_alpha, &width, &height,
                                      &dpi_x, &dpi_y, &src_pixels, &src_size );
    if (FAILED( hr )) return hr;

    if (src_fmt == format && src_alpha == alpha)
    {
        hr = create_software_bitmap( format, width, height, alpha, FALSE, dpi_x, dpi_y, &dst );
        if (SUCCEEDED( hr ))
        {
            dst_impl = impl_from_ISoftwareBitmap( dst );
            memcpy( dst_impl->data->pixels, src_pixels,
                    src_size < dst_impl->data->size ? src_size : dst_impl->data->size );
            *value = dst;
        }
        free( src_pixels );
        return hr;
    }

    if (!is_convertible_format( src_fmt ) || !is_convertible_format( format ))
    {
        free( src_pixels );
        return E_INVALIDARG;
    }

    hr = create_software_bitmap( format, width, height, alpha, FALSE, dpi_x, dpi_y, &dst );
    if (SUCCEEDED( hr ))
    {
        dst_impl = impl_from_ISoftwareBitmap( dst );
        convert_pixels( src_pixels, src_fmt, src_alpha,
                        dst_impl->data->pixels, format, alpha, width, height );
        *value = dst;
    }

    free( src_pixels );
    return hr;
}

static HRESULT WINAPI sb_statics_Convert( ISoftwareBitmapStatics *iface,
        ISoftwareBitmap *source, BitmapPixelFormat format, ISoftwareBitmap **value )
{
    BitmapAlphaMode alpha;
    HRESULT hr;

    TRACE( "iface %p, source %p, format %d, value %p.\n", iface, source, format, value );

    if (!value) return E_POINTER;
    *value = NULL;
    if (!source) return E_INVALIDARG;

    hr = get_default_alpha_mode( format, &alpha );
    if (FAILED( hr )) return hr;

    return sb_statics_ConvertWithAlpha( iface, source, format, alpha, value );
}

static HRESULT WINAPI sb_statics_CreateCopyWithAlphaFromBuffer( ISoftwareBitmapStatics *iface,
        IBuffer *source, BitmapPixelFormat format, INT32 width, INT32 height,
        BitmapAlphaMode alpha, ISoftwareBitmap **value )
{
    ISoftwareBitmap *sb = NULL;
    HRESULT hr;

    TRACE( "iface %p, source %p, format %d, width %d, height %d, alpha %d, value %p.\n",
           iface, source, format, width, height, alpha, value );

    if (!value) return E_POINTER;
    *value = NULL;
    if (!source) return E_INVALIDARG;

    hr = create_software_bitmap( format, width, height, alpha, FALSE, 96.0, 96.0, &sb );
    if (FAILED( hr )) return hr;

    hr = ISoftwareBitmap_CopyFromBuffer( sb, source );
    if (FAILED( hr ))
    {
        ISoftwareBitmap_Release( sb );
        return hr;
    }

    *value = sb;
    return S_OK;
}

static HRESULT WINAPI sb_statics_CreateCopyFromBuffer( ISoftwareBitmapStatics *iface,
        IBuffer *source, BitmapPixelFormat format, INT32 width, INT32 height,
        ISoftwareBitmap **value )
{
    BitmapAlphaMode alpha;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!source) return E_INVALIDARG;

    hr = get_default_alpha_mode( format, &alpha );
    if (FAILED( hr )) return hr;

    return sb_statics_CreateCopyWithAlphaFromBuffer( iface, source, format, width, height, alpha, value );
}

static HRESULT WINAPI sb_statics_CreateCopyFromSurfaceAsync( ISoftwareBitmapStatics *iface,
        IDirect3DSurface *surface, __FIAsyncOperation_1_Windows__CGraphics__CImaging__CSoftwareBitmap **value )
{
    FIXME( "iface %p, surface %p, value %p stub!\n", iface, surface, value );
    if (!value) return E_POINTER;
    *value = NULL;
    if (!surface) return E_INVALIDARG;
    return E_NOTIMPL;
}

static HRESULT WINAPI sb_statics_CreateCopyWithAlphaFromSurfaceAsync( ISoftwareBitmapStatics *iface,
        IDirect3DSurface *surface, BitmapAlphaMode alpha,
        __FIAsyncOperation_1_Windows__CGraphics__CImaging__CSoftwareBitmap **value )
{
    FIXME( "iface %p, surface %p, alpha %d, value %p stub!\n", iface, surface, alpha, value );
    if (!value) return E_POINTER;
    *value = NULL;
    if (!surface) return E_INVALIDARG;
    return E_NOTIMPL;
}

static const struct ISoftwareBitmapStaticsVtbl sb_statics_vtbl =
{
    sb_statics_QueryInterface,
    sb_statics_AddRef,
    sb_statics_Release,
    sb_statics_GetIids,
    sb_statics_GetRuntimeClassName,
    sb_statics_GetTrustLevel,
    sb_statics_Copy,
    sb_statics_Convert,
    sb_statics_ConvertWithAlpha,
    sb_statics_CreateCopyFromBuffer,
    sb_statics_CreateCopyWithAlphaFromBuffer,
    sb_statics_CreateCopyFromSurfaceAsync,
    sb_statics_CreateCopyWithAlphaFromSurfaceAsync,
};

DEFINE_IINSPECTABLE( sb_native_factory, ISoftwareBitmapNativeFactory, struct software_bitmap_statics,
                     IActivationFactory_iface )

static HRESULT WINAPI sb_native_factory_CreateFromWICBitmap( ISoftwareBitmapNativeFactory *iface,
        IWICBitmap *data, BOOL force_read_only, REFIID riid, void **ppv )
{
    UINT width = 0, height = 0;
    DOUBLE dpi_x = 96.0, dpi_y = 96.0;
    WICPixelFormatGUID wic_fmt;
    BitmapPixelFormat format;
    BitmapAlphaMode alpha;
    IWICBitmapSource *source = NULL;
    IWICImagingFactory *wic_factory = NULL;
    IWICFormatConverter *converter = NULL;
    ISoftwareBitmap *sb = NULL;
    struct software_bitmap *sb_impl;
    HRESULT hr;

    TRACE( "iface %p, data %p, force_read_only %d, riid %s, ppv %p.\n",
           iface, data, force_read_only, debugstr_guid( riid ), ppv );

    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!data || !riid) return E_INVALIDARG;

    hr = IWICBitmap_GetSize( data, &width, &height );
    if (FAILED( hr )) return hr;
    if (!width || !height || width > INT32_MAX || height > INT32_MAX) return E_INVALIDARG;

    if (FAILED( IWICBitmap_GetResolution( data, &dpi_x, &dpi_y ) ) || dpi_x <= 0.0 || dpi_y <= 0.0)
    {
        dpi_x = 96.0;
        dpi_y = 96.0;
    }

    hr = IWICBitmap_GetPixelFormat( data, &wic_fmt );
    if (FAILED( hr )) return hr;

    if (wic_format_to_bitmap_format( &wic_fmt, &format, &alpha ))
    {
        source = (IWICBitmapSource *)data;
        IWICBitmapSource_AddRef( source );
    }
    else
    {
        hr = WICCreateImagingFactory_Proxy( WINCODEC_SDK_VERSION, &wic_factory );
        if (FAILED( hr )) return hr;

        hr = IWICImagingFactory_CreateFormatConverter( wic_factory, &converter );
        IWICImagingFactory_Release( wic_factory );
        if (FAILED( hr )) return hr;

        hr = IWICFormatConverter_Initialize( converter, (IWICBitmapSource *)data,
                                             &GUID_WICPixelFormat32bppPBGRA,
                                             WICBitmapDitherTypeNone, NULL, 0.0,
                                             WICBitmapPaletteTypeCustom );
        if (FAILED( hr ))
        {
            IWICFormatConverter_Release( converter );
            return hr;
        }
        format = BitmapPixelFormat_Bgra8;
        alpha = BitmapAlphaMode_Premultiplied;
        source = (IWICBitmapSource *)converter;
    }

    hr = create_software_bitmap( format, (INT32)width, (INT32)height, alpha,
                                 force_read_only, dpi_x, dpi_y, &sb );
    if (SUCCEEDED( hr ))
    {
        sb_impl = impl_from_ISoftwareBitmap( sb );
        hr = IWICBitmapSource_CopyPixels( source, NULL,
                                          (UINT)sb_impl->data->planes[0].Stride,
                                          sb_impl->data->size,
                                          sb_impl->data->pixels );
        if (SUCCEEDED( hr ))
            hr = ISoftwareBitmap_QueryInterface( sb, riid, ppv );
        ISoftwareBitmap_Release( sb );
    }

    IWICBitmapSource_Release( source );
    return hr;
}

static HRESULT WINAPI sb_native_factory_CreateFromMF2DBuffer2( ISoftwareBitmapNativeFactory *iface,
        void *data, REFGUID subtype, UINT32 width, UINT32 height, BOOL force_read_only,
        const void *min_display_aperture, REFIID riid, void **ppv )
{
    FIXME( "iface %p, data %p, subtype %s, %ux%u, ro %d, riid %s stub!\n",
           iface, data, debugstr_guid( subtype ), width, height, force_read_only, debugstr_guid( riid ) );
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    return E_NOTIMPL;
}

static const ISoftwareBitmapNativeFactoryVtbl sb_native_factory_vtbl =
{
    sb_native_factory_QueryInterface,
    sb_native_factory_AddRef,
    sb_native_factory_Release,
    sb_native_factory_GetIids,
    sb_native_factory_GetRuntimeClassName,
    sb_native_factory_GetTrustLevel,
    sb_native_factory_CreateFromWICBitmap,
    sb_native_factory_CreateFromMF2DBuffer2,
};

static HRESULT WINAPI statics_agile_QueryInterface( IAgileObject *iface, REFIID iid, void **out )
{
    struct software_bitmap_statics *impl = statics_from_IAgileObject( iface );
    return IActivationFactory_QueryInterface( &impl->IActivationFactory_iface, iid, out );
}

static ULONG WINAPI statics_agile_AddRef( IAgileObject *iface )
{
    struct software_bitmap_statics *impl = statics_from_IAgileObject( iface );
    return IActivationFactory_AddRef( &impl->IActivationFactory_iface );
}

static ULONG WINAPI statics_agile_Release( IAgileObject *iface )
{
    struct software_bitmap_statics *impl = statics_from_IAgileObject( iface );
    return IActivationFactory_Release( &impl->IActivationFactory_iface );
}

static const struct IAgileObjectVtbl statics_agile_vtbl =
{
    statics_agile_QueryInterface,
    statics_agile_AddRef,
    statics_agile_Release,
};

static struct software_bitmap_statics software_bitmap_statics =
{
    { &factory_vtbl },
    { &sb_factory_vtbl },
    { &sb_statics_vtbl },
    { &sb_native_factory_vtbl },
    { &statics_agile_vtbl },
    1,
};

/* ============================================================================
 * DLL Exports
 * ============================================================================ */

HRESULT WINAPI DllCanUnloadNow( void )
{
    return S_FALSE;
}

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid( clsid ), debugstr_guid( riid ), out );
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *name = WindowsGetStringRawBuffer( classid, NULL );

    TRACE( "classid %s, factory %p.\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_INVALIDARG;
    *factory = NULL;
    if (!name) return CLASS_E_CLASSNOTAVAILABLE;

    if (!wcscmp( name, RuntimeClass_Windows_Graphics_Imaging_SoftwareBitmap ))
        return IActivationFactory_QueryInterface( &software_bitmap_statics.IActivationFactory_iface,
                                                  &IID_IActivationFactory, (void **)factory );

    return CLASS_E_CLASSNOTAVAILABLE;
}
