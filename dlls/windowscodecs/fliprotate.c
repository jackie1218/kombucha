/*
 * Copyright 2010 Vincent Povirk for CodeWeavers
 * Copyright 2024 Dmitry Timoshkov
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
#include <limits.h>

#define COBJMACROS

#include "windef.h"
#include "winbase.h"
#include "objbase.h"

#include "wincodecs_private.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wincodecs);

typedef struct FlipRotator {
    IWICBitmapFlipRotator IWICBitmapFlipRotator_iface;
    LONG ref;
    IWICBitmapSource *source;
    int flip_x;
    int flip_y;
    int swap_xy;
    UINT bpp;
    CRITICAL_SECTION lock; /* must be held when initialized */
} FlipRotator;

static inline FlipRotator *impl_from_IWICBitmapFlipRotator(IWICBitmapFlipRotator *iface)
{
    return CONTAINING_RECORD(iface, FlipRotator, IWICBitmapFlipRotator_iface);
}

static HRESULT WINAPI FlipRotator_QueryInterface(IWICBitmapFlipRotator *iface, REFIID iid,
    void **ppv)
{
    FlipRotator *This = impl_from_IWICBitmapFlipRotator(iface);
    TRACE("(%p,%s,%p)\n", iface, debugstr_guid(iid), ppv);

    if (!ppv) return E_INVALIDARG;

    if (IsEqualIID(&IID_IUnknown, iid) ||
        IsEqualIID(&IID_IWICBitmapSource, iid) ||
        IsEqualIID(&IID_IWICBitmapFlipRotator, iid))
    {
        *ppv = &This->IWICBitmapFlipRotator_iface;
    }
    else
    {
        *ppv = NULL;
        return E_NOINTERFACE;
    }

    IUnknown_AddRef((IUnknown*)*ppv);
    return S_OK;
}

static ULONG WINAPI FlipRotator_AddRef(IWICBitmapFlipRotator *iface)
{
    FlipRotator *This = impl_from_IWICBitmapFlipRotator(iface);
    ULONG ref = InterlockedIncrement(&This->ref);

    TRACE("(%p) refcount=%lu\n", iface, ref);

    return ref;
}

static ULONG WINAPI FlipRotator_Release(IWICBitmapFlipRotator *iface)
{
    FlipRotator *This = impl_from_IWICBitmapFlipRotator(iface);
    ULONG ref = InterlockedDecrement(&This->ref);

    TRACE("(%p) refcount=%lu\n", iface, ref);

    if (ref == 0)
    {
        This->lock.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection(&This->lock);
        if (This->source) IWICBitmapSource_Release(This->source);
        free(This);
    }

    return ref;
}

static HRESULT WINAPI FlipRotator_GetSize(IWICBitmapFlipRotator *iface,
    UINT *puiWidth, UINT *puiHeight)
{
    FlipRotator *This = impl_from_IWICBitmapFlipRotator(iface);
    TRACE("(%p,%p,%p)\n", iface, puiWidth, puiHeight);

    if (!This->source)
        return WINCODEC_ERR_WRONGSTATE;
    else if (This->swap_xy)
        return IWICBitmapSource_GetSize(This->source, puiHeight, puiWidth);
    else
        return IWICBitmapSource_GetSize(This->source, puiWidth, puiHeight);
}

static HRESULT WINAPI FlipRotator_GetPixelFormat(IWICBitmapFlipRotator *iface,
    WICPixelFormatGUID *pPixelFormat)
{
    FlipRotator *This = impl_from_IWICBitmapFlipRotator(iface);
    TRACE("(%p,%p)\n", iface, pPixelFormat);

    if (!This->source)
        return WINCODEC_ERR_WRONGSTATE;
    else
        return IWICBitmapSource_GetPixelFormat(This->source, pPixelFormat);
}

static HRESULT WINAPI FlipRotator_GetResolution(IWICBitmapFlipRotator *iface,
    double *pDpiX, double *pDpiY)
{
    FlipRotator *This = impl_from_IWICBitmapFlipRotator(iface);
    TRACE("(%p,%p,%p)\n", iface, pDpiX, pDpiY);

    if (!This->source)
        return WINCODEC_ERR_WRONGSTATE;
    else if (This->swap_xy)
        return IWICBitmapSource_GetResolution(This->source, pDpiY, pDpiX);
    else
        return IWICBitmapSource_GetResolution(This->source, pDpiX, pDpiY);
}

static HRESULT WINAPI FlipRotator_CopyPalette(IWICBitmapFlipRotator *iface,
    IWICPalette *pIPalette)
{
    FlipRotator *This = impl_from_IWICBitmapFlipRotator(iface);
    TRACE("(%p,%p)\n", iface, pIPalette);

    if (!This->source)
        return WINCODEC_ERR_WRONGSTATE;
    else
        return IWICBitmapSource_CopyPalette(This->source, pIPalette);
}

#define FLIPROTATE_TILE_SIZE 32

static void flip_horizontal_rows(const BYTE *src_buf, UINT src_stride,
    BYTE *dst_buf, UINT dst_stride, UINT dst_w, UINT dst_h,
    UINT bpp_bytes, int flip_y)
{
    UINT dy, dx;

    for (dy = 0; dy < dst_h; dy++)
    {
        const BYTE *src_row = src_buf + (size_t)(flip_y ? (dst_h - 1 - dy) : dy) * src_stride;
        BYTE *dst = dst_buf + (size_t)dy * dst_stride;

        if (bpp_bytes == 4)
        {
            const BYTE *s = src_row + (size_t)dst_w * 4;
            for (dx = 0; dx < dst_w; dx++)
            {
                s -= 4;
                memcpy(dst, s, 4);
                dst += 4;
            }
        }
        else if (bpp_bytes == 3)
        {
            const BYTE *s = src_row + (size_t)dst_w * 3;
            for (dx = 0; dx < dst_w; dx++)
            {
                s -= 3;
                dst[0] = s[0];
                dst[1] = s[1];
                dst[2] = s[2];
                dst += 3;
            }
        }
        else if (bpp_bytes == 2)
        {
            const BYTE *s = src_row + (size_t)dst_w * 2;
            for (dx = 0; dx < dst_w; dx++)
            {
                s -= 2;
                memcpy(dst, s, 2);
                dst += 2;
            }
        }
        else if (bpp_bytes == 1)
        {
            const BYTE *s = src_row + dst_w;
            for (dx = 0; dx < dst_w; dx++)
                *dst++ = *--s;
        }
        else
        {
            const BYTE *s = src_row + (size_t)dst_w * bpp_bytes;
            for (dx = 0; dx < dst_w; dx++)
            {
                s -= bpp_bytes;
                memcpy(dst, s, bpp_bytes);
                dst += bpp_bytes;
            }
        }
    }
}

static void transpose_tiled(const BYTE *src_buf, UINT src_stride,
    BYTE *dst_buf, UINT dst_stride, UINT dst_w, UINT dst_h,
    UINT bpp_bytes, int flip_x, int flip_y)
{
    INT_PTR src_step = flip_x ? -(INT_PTR)src_stride : (INT_PTR)src_stride;
    UINT ty, tx;

    for (ty = 0; ty < dst_h; ty += FLIPROTATE_TILE_SIZE)
    {
        UINT ty_end = ty + FLIPROTATE_TILE_SIZE < dst_h ? ty + FLIPROTATE_TILE_SIZE : dst_h;

        for (tx = 0; tx < dst_w; tx += FLIPROTATE_TILE_SIZE)
        {
            UINT tx_end = tx + FLIPROTATE_TILE_SIZE < dst_w ? tx + FLIPROTATE_TILE_SIZE : dst_w;
            UINT src_row_start = flip_x ? (dst_w - 1 - tx) : tx;
            UINT dy;

            for (dy = ty; dy < ty_end; dy++)
            {
                UINT src_col = flip_y ? (dst_h - 1 - dy) : dy;
                const BYTE *src_base = src_buf + (size_t)src_col * bpp_bytes;
                INT_PTR src_off = (INT_PTR)src_row_start * (INT_PTR)src_stride;
                BYTE *dst = dst_buf + (size_t)dy * dst_stride + (size_t)tx * bpp_bytes;
                UINT dx;

                if (bpp_bytes == 4)
                {
                    for (dx = tx; dx < tx_end; dx++)
                    {
                        memcpy(dst, src_base + src_off, 4);
                        dst += 4;
                        src_off += src_step;
                    }
                }
                else if (bpp_bytes == 3)
                {
                    for (dx = tx; dx < tx_end; dx++)
                    {
                        const BYTE *s = src_base + src_off;
                        dst[0] = s[0];
                        dst[1] = s[1];
                        dst[2] = s[2];
                        dst += 3;
                        src_off += src_step;
                    }
                }
                else if (bpp_bytes == 2)
                {
                    for (dx = tx; dx < tx_end; dx++)
                    {
                        memcpy(dst, src_base + src_off, 2);
                        dst += 2;
                        src_off += src_step;
                    }
                }
                else if (bpp_bytes == 1)
                {
                    for (dx = tx; dx < tx_end; dx++)
                    {
                        *dst++ = src_base[src_off];
                        src_off += src_step;
                    }
                }
                else
                {
                    for (dx = tx; dx < tx_end; dx++)
                    {
                        memcpy(dst, src_base + src_off, bpp_bytes);
                        dst += bpp_bytes;
                        src_off += src_step;
                    }
                }
            }
        }
    }
}

static HRESULT WINAPI FlipRotator_CopyPixels(IWICBitmapFlipRotator *iface,
    const WICRect *prc, UINT cbStride, UINT cbBufferSize, BYTE *pbBuffer)
{
    FlipRotator *This = impl_from_IWICBitmapFlipRotator(iface);
    HRESULT hr;
    UINT width, height, dst_w, dst_h;
    ULONGLONG bytes_per_row, src_stride_64, src_size_64;
    WICRect src_rc;
    WICRect rect;
    BYTE *src_buf;

    TRACE("(%p,%s,%u,%u,%p)\n", iface, debug_wic_rect(prc), cbStride, cbBufferSize, pbBuffer);

    if (!This->source) return WINCODEC_ERR_WRONGSTATE;

    hr = IWICBitmapFlipRotator_GetSize(iface, &width, &height);
    if (FAILED(hr)) return hr;

    if (!prc)
    {
        rect.X = 0;
        rect.Y = 0;
        rect.Width = width;
        rect.Height = height;
        prc = &rect;
    }

    if (prc->X < 0 || prc->Y < 0 || prc->Width < 0 || prc->Height < 0 ||
        (UINT)prc->X > width || (UINT)prc->Width > width - (UINT)prc->X ||
        (UINT)prc->Y > height || (UINT)prc->Height > height - (UINT)prc->Y)
        return E_INVALIDARG;

    dst_w = (UINT)prc->Width;
    dst_h = (UINT)prc->Height;

    if ((This->swap_xy || This->flip_x) && (This->bpp < 8 || (This->bpp % 8) != 0))
    {
        FIXME("Flipping x and rotating are not implemented for %u bpp bitmap\n", This->bpp);
        return E_NOTIMPL;
    }

    if (!dst_w || !dst_h)
        return S_OK;

    if (!pbBuffer)
        return E_INVALIDARG;

    bytes_per_row = ((ULONGLONG)This->bpp * dst_w + 7) / 8;
    if (cbStride < bytes_per_row)
        return E_INVALIDARG;
    if ((ULONGLONG)cbStride * (dst_h - 1) + bytes_per_row > cbBufferSize)
        return E_INVALIDARG;

    if (!This->swap_xy && !This->flip_x)
    {
        UINT y, src_stride;

        if (!This->flip_y)
            return IWICBitmapSource_CopyPixels(This->source, prc, cbStride, cbBufferSize, pbBuffer);

        src_rc.X = prc->X;
        src_rc.Y = height - (UINT)prc->Y - dst_h;
        src_rc.Width = dst_w;
        src_rc.Height = dst_h;

        src_size_64 = bytes_per_row * dst_h;
        if (bytes_per_row > UINT_MAX || src_size_64 > UINT_MAX)
            return E_OUTOFMEMORY;

        src_stride = (UINT)bytes_per_row;
        src_buf = malloc((size_t)src_size_64);
        if (!src_buf)
            return E_OUTOFMEMORY;

        hr = IWICBitmapSource_CopyPixels(This->source, &src_rc, src_stride, (UINT)src_size_64, src_buf);
        if (SUCCEEDED(hr))
        {
            for (y = 0; y < dst_h; y++)
                memcpy(pbBuffer + (size_t)y * cbStride,
                    src_buf + (size_t)(dst_h - 1 - y) * src_stride, src_stride);
        }

        free(src_buf);
        return hr;
    }
    else
    {
        UINT bpp_bytes = This->bpp / 8;
        UINT srcx_min = This->flip_x ? (width - (UINT)prc->X - dst_w) : (UINT)prc->X;
        UINT srcy_min = This->flip_y ? (height - (UINT)prc->Y - dst_h) : (UINT)prc->Y;

        src_rc.X = This->swap_xy ? srcy_min : srcx_min;
        src_rc.Y = This->swap_xy ? srcx_min : srcy_min;
        src_rc.Width = This->swap_xy ? dst_h : dst_w;
        src_rc.Height = This->swap_xy ? dst_w : dst_h;

        src_stride_64 = (ULONGLONG)src_rc.Width * bpp_bytes;
        src_size_64 = src_stride_64 * (UINT)src_rc.Height;
        if (src_stride_64 > UINT_MAX || src_size_64 > UINT_MAX)
            return E_OUTOFMEMORY;

        src_buf = malloc((size_t)src_size_64);
        if (!src_buf)
            return E_OUTOFMEMORY;

        hr = IWICBitmapSource_CopyPixels(This->source, &src_rc, (UINT)src_stride_64,
            (UINT)src_size_64, src_buf);
        if (SUCCEEDED(hr))
        {
            if (This->swap_xy)
                transpose_tiled(src_buf, (UINT)src_stride_64, pbBuffer, cbStride,
                    dst_w, dst_h, bpp_bytes, This->flip_x, This->flip_y);
            else
                flip_horizontal_rows(src_buf, (UINT)src_stride_64, pbBuffer, cbStride,
                    dst_w, dst_h, bpp_bytes, This->flip_y);
        }

        free(src_buf);
        return hr;
    }
}

static HRESULT WINAPI FlipRotator_Initialize(IWICBitmapFlipRotator *iface,
    IWICBitmapSource *pISource, WICBitmapTransformOptions options)
{
    FlipRotator *This = impl_from_IWICBitmapFlipRotator(iface);
    GUID pf;
    HRESULT hr=S_OK;

    TRACE("(%p,%p,%u)\n", iface, pISource, options);

    EnterCriticalSection(&This->lock);

    if (This->source)
    {
        hr = WINCODEC_ERR_WRONGSTATE;
        goto end;
    }

    switch (options & 3)
    {
    case WICBitmapTransformRotate0:
        break;

    case WICBitmapTransformRotate90:
        This->swap_xy = 1;
        This->flip_x = 1;
        break;

    case WICBitmapTransformRotate180:
        This->flip_x = 1;
        This->flip_y = 1;
        break;

    case WICBitmapTransformRotate270:
        This->swap_xy = 1;
        This->flip_y = 1;
        break;
    }

    if (options&WICBitmapTransformFlipHorizontal)
    {
        if (This->swap_xy)
            This->flip_y = !This->flip_y;
        else
            This->flip_x = !This->flip_x;
    }

    if (options&WICBitmapTransformFlipVertical)
    {
        if (This->swap_xy)
            This->flip_x = !This->flip_x;
        else
            This->flip_y = !This->flip_y;
    }

    hr = IWICBitmapSource_GetPixelFormat(pISource, &pf);
    if (SUCCEEDED(hr))
        hr = get_pixelformat_bpp(&pf, &This->bpp);

    IWICBitmapSource_AddRef(pISource);
    This->source = pISource;

end:
    LeaveCriticalSection(&This->lock);

    return hr;
}

static const IWICBitmapFlipRotatorVtbl FlipRotator_Vtbl = {
    FlipRotator_QueryInterface,
    FlipRotator_AddRef,
    FlipRotator_Release,
    FlipRotator_GetSize,
    FlipRotator_GetPixelFormat,
    FlipRotator_GetResolution,
    FlipRotator_CopyPalette,
    FlipRotator_CopyPixels,
    FlipRotator_Initialize
};

HRESULT FlipRotator_Create(IWICBitmapFlipRotator **fliprotator)
{
    FlipRotator *This;

    This = malloc(sizeof(FlipRotator));
    if (!This) return E_OUTOFMEMORY;

    This->IWICBitmapFlipRotator_iface.lpVtbl = &FlipRotator_Vtbl;
    This->ref = 1;
    This->source = NULL;
    This->flip_x = 0;
    This->flip_y = 0;
    This->swap_xy = 0;
    This->bpp = 0;
    InitializeCriticalSectionEx(&This->lock, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO);
    This->lock.DebugInfo->Spare[0] = (DWORD_PTR)(__FILE__ ": FlipRotator.lock");

    *fliprotator = &This->IWICBitmapFlipRotator_iface;

    return S_OK;
}
