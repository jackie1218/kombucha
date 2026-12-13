/*
 * D3DX11 extra entry points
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
#include <stdlib.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "objbase.h"

#include "d3dx11.h"
#include "d3dx11core.h"
#include "d3dx11tex.h"
#include "d3dcompiler.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(d3dx);

static HRESULT load_file_to_memory(HANDLE file, void **out_data, SIZE_T *out_size)
{
    LARGE_INTEGER file_size;
    DWORD bytes_read;
    void *buf;

    if (!GetFileSizeEx(file, &file_size) || file_size.QuadPart < 0 || file_size.QuadPart > 0x7fffffff)
        return E_FAIL;

    buf = malloc((SIZE_T)file_size.QuadPart + 1);
    if (!buf)
        return E_OUTOFMEMORY;

    if (file_size.QuadPart > 0 && (!ReadFile(file, buf, (DWORD)file_size.QuadPart, &bytes_read, NULL)
            || bytes_read != (DWORD)file_size.QuadPart))
    {
        free(buf);
        return E_FAIL;
    }
    ((char *)buf)[file_size.QuadPart] = 0;
    *out_data = buf;
    *out_size = (SIZE_T)file_size.QuadPart;
    return S_OK;
}

static HRESULT load_resource_to_memory_a(HMODULE module, const char *resource, const void **out_data, SIZE_T *out_size)
{
    HRSRC rsrc;
    HGLOBAL mem;
    const void *data;
    DWORD size;

    rsrc = FindResourceA(module, resource, (const char *)RT_RCDATA);
    if (!rsrc)
        return D3DX11_ERR_INVALID_DATA;
    mem = LoadResource(module, rsrc);
    if (!mem)
        return E_FAIL;
    data = LockResource(mem);
    size = SizeofResource(module, rsrc);
    if (!data)
        return E_FAIL;
    *out_data = data;
    *out_size = size;
    return S_OK;
}

static HRESULT load_resource_to_memory_w(HMODULE module, const WCHAR *resource, const void **out_data, SIZE_T *out_size)
{
    HRSRC rsrc;
    HGLOBAL mem;
    const void *data;
    DWORD size;

    rsrc = FindResourceW(module, resource, (const WCHAR *)RT_RCDATA);
    if (!rsrc)
        return D3DX11_ERR_INVALID_DATA;
    mem = LoadResource(module, rsrc);
    if (!mem)
        return E_FAIL;
    data = LockResource(mem);
    size = SizeofResource(module, rsrc);
    if (!data)
        return E_FAIL;
    *out_data = data;
    *out_size = size;
    return S_OK;
}

HRESULT WINAPI D3DX11CompileFromResourceA(HMODULE module, const char *resource, const char *filename,
        const D3D10_SHADER_MACRO *defines, ID3D10Include *include, const char *entrypoint, const char *profile,
        UINT flags1, UINT flags2, ID3DX11ThreadPump *pump, ID3D10Blob **shader, ID3D10Blob **error_msgs,
        HRESULT *hresult)
{
    const void *data;
    SIZE_T size;
    HRESULT hr;

    hr = load_resource_to_memory_a(module, resource, &data, &size);
    if (FAILED(hr))
    {
        if (hresult) *hresult = hr;
        return hr;
    }
    return D3DX11CompileFromMemory(data, size, filename, defines, include, entrypoint, profile,
            flags1, flags2, pump, shader, error_msgs, hresult);
}

HRESULT WINAPI D3DX11CompileFromResourceW(HMODULE module, const WCHAR *resource, const WCHAR *filename,
        const D3D10_SHADER_MACRO *defines, ID3D10Include *include, const char *entrypoint, const char *profile,
        UINT flags1, UINT flags2, ID3DX11ThreadPump *pump, ID3D10Blob **shader, ID3D10Blob **error_msgs,
        HRESULT *hresult)
{
    const void *data;
    SIZE_T size;
    HRESULT hr;

    hr = load_resource_to_memory_w(module, resource, &data, &size);
    if (FAILED(hr))
    {
        if (hresult) *hresult = hr;
        return hr;
    }
    return D3DX11CompileFromMemory(data, size, NULL, defines, include, entrypoint, profile,
            flags1, flags2, pump, shader, error_msgs, hresult);
}

HRESULT WINAPI D3DX11PreprocessShaderFromMemory(const void *src_data, SIZE_T src_data_size,
        const char *source_name, const D3D10_SHADER_MACRO *defines, ID3D10Include *include,
        ID3DX11ThreadPump *pump, ID3D10Blob **shader_text, ID3D10Blob **error_msgs, HRESULT *hresult)
{
    HRESULT hr;

    TRACE("src_data %p, src_data_size %Iu, source_name %s.\n", src_data, src_data_size, debugstr_a(source_name));

    if (pump)
        FIXME("D3DX11 thread pump is currently unimplemented.\n");

    hr = D3DPreprocess(src_data, src_data_size, source_name, defines, include, shader_text, error_msgs);
    if (hresult)
        *hresult = hr;
    return hr;
}

HRESULT WINAPI D3DX11PreprocessShaderFromFileA(const char *filename, const D3D10_SHADER_MACRO *defines,
        ID3D10Include *include, ID3DX11ThreadPump *pump, ID3D10Blob **shader_text, ID3D10Blob **error_msgs,
        HRESULT *hresult)
{
    HANDLE file;
    void *data;
    SIZE_T size;
    HRESULT hr;

    if (!filename)
        return E_INVALIDARG;

    file = CreateFileA(filename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        if (hresult) *hresult = hr;
        return hr;
    }
    hr = load_file_to_memory(file, &data, &size);
    CloseHandle(file);
    if (FAILED(hr))
    {
        if (hresult) *hresult = hr;
        return hr;
    }

    hr = D3DX11PreprocessShaderFromMemory(data, size, filename, defines, include, pump, shader_text, error_msgs, hresult);
    free(data);
    return hr;
}

HRESULT WINAPI D3DX11PreprocessShaderFromFileW(const WCHAR *filename, const D3D10_SHADER_MACRO *defines,
        ID3D10Include *include, ID3DX11ThreadPump *pump, ID3D10Blob **shader_text, ID3D10Blob **error_msgs,
        HRESULT *hresult)
{
    HANDLE file;
    void *data;
    SIZE_T size;
    HRESULT hr;

    if (!filename)
        return E_INVALIDARG;

    file = CreateFileW(filename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        if (hresult) *hresult = hr;
        return hr;
    }
    hr = load_file_to_memory(file, &data, &size);
    CloseHandle(file);
    if (FAILED(hr))
    {
        if (hresult) *hresult = hr;
        return hr;
    }

    hr = D3DX11PreprocessShaderFromMemory(data, size, NULL, defines, include, pump, shader_text, error_msgs, hresult);
    free(data);
    return hr;
}

HRESULT WINAPI D3DX11PreprocessShaderFromResourceA(HMODULE module, const char *resource, const char *filename,
        const D3D10_SHADER_MACRO *defines, ID3D10Include *include, ID3DX11ThreadPump *pump,
        ID3D10Blob **shader_text, ID3D10Blob **error_msgs, HRESULT *hresult)
{
    const void *data;
    SIZE_T size;
    HRESULT hr;

    hr = load_resource_to_memory_a(module, resource, &data, &size);
    if (FAILED(hr))
    {
        if (hresult) *hresult = hr;
        return hr;
    }
    return D3DX11PreprocessShaderFromMemory(data, size, filename, defines, include, pump, shader_text, error_msgs, hresult);
}

HRESULT WINAPI D3DX11PreprocessShaderFromResourceW(HMODULE module, const WCHAR *resource, const WCHAR *filename,
        const D3D10_SHADER_MACRO *defines, ID3D10Include *include, ID3DX11ThreadPump *pump,
        ID3D10Blob **shader_text, ID3D10Blob **error_msgs, HRESULT *hresult)
{
    const void *data;
    SIZE_T size;
    HRESULT hr;

    hr = load_resource_to_memory_w(module, resource, &data, &size);
    if (FAILED(hr))
    {
        if (hresult) *hresult = hr;
        return hr;
    }
    return D3DX11PreprocessShaderFromMemory(data, size, NULL, defines, include, pump, shader_text, error_msgs, hresult);
}

HRESULT WINAPI D3DX11CreateShaderResourceViewFromFileA(ID3D11Device *device, const char *filename,
        D3DX11_IMAGE_LOAD_INFO *load_info, ID3DX11ThreadPump *pump, ID3D11ShaderResourceView **srv,
        HRESULT *hresult)
{
    HANDLE file;
    void *data;
    SIZE_T size;
    HRESULT hr;

    if (!device || !filename || !srv)
        return E_INVALIDARG;
    *srv = NULL;

    file = CreateFileA(filename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        if (hresult) *hresult = hr;
        return hr;
    }
    hr = load_file_to_memory(file, &data, &size);
    CloseHandle(file);
    if (FAILED(hr))
    {
        if (hresult) *hresult = hr;
        return hr;
    }

    hr = D3DX11CreateShaderResourceViewFromMemory(device, data, size, load_info, pump, srv, hresult);
    free(data);
    return hr;
}

HRESULT WINAPI D3DX11CreateShaderResourceViewFromFileW(ID3D11Device *device, const WCHAR *filename,
        D3DX11_IMAGE_LOAD_INFO *load_info, ID3DX11ThreadPump *pump, ID3D11ShaderResourceView **srv,
        HRESULT *hresult)
{
    HANDLE file;
    void *data;
    SIZE_T size;
    HRESULT hr;

    if (!device || !filename || !srv)
        return E_INVALIDARG;
    *srv = NULL;

    file = CreateFileW(filename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        if (hresult) *hresult = hr;
        return hr;
    }
    hr = load_file_to_memory(file, &data, &size);
    CloseHandle(file);
    if (FAILED(hr))
    {
        if (hresult) *hresult = hr;
        return hr;
    }

    hr = D3DX11CreateShaderResourceViewFromMemory(device, data, size, load_info, pump, srv, hresult);
    free(data);
    return hr;
}

HRESULT WINAPI D3DX11CreateShaderResourceViewFromResourceA(ID3D11Device *device, HMODULE module,
        const char *resource, D3DX11_IMAGE_LOAD_INFO *load_info, ID3DX11ThreadPump *pump,
        ID3D11ShaderResourceView **srv, HRESULT *hresult)
{
    const void *data;
    SIZE_T size;
    HRESULT hr;

    if (!device || !srv)
        return E_INVALIDARG;
    *srv = NULL;

    hr = load_resource_to_memory_a(module, resource, &data, &size);
    if (FAILED(hr))
    {
        if (hresult) *hresult = hr;
        return hr;
    }
    return D3DX11CreateShaderResourceViewFromMemory(device, data, size, load_info, pump, srv, hresult);
}

HRESULT WINAPI D3DX11CreateShaderResourceViewFromResourceW(ID3D11Device *device, HMODULE module,
        const WCHAR *resource, D3DX11_IMAGE_LOAD_INFO *load_info, ID3DX11ThreadPump *pump,
        ID3D11ShaderResourceView **srv, HRESULT *hresult)
{
    const void *data;
    SIZE_T size;
    HRESULT hr;

    if (!device || !srv)
        return E_INVALIDARG;
    *srv = NULL;

    hr = load_resource_to_memory_w(module, resource, &data, &size);
    if (FAILED(hr))
    {
        if (hresult) *hresult = hr;
        return hr;
    }
    return D3DX11CreateShaderResourceViewFromMemory(device, data, size, load_info, pump, srv, hresult);
}

HRESULT WINAPI D3DX11ComputeNormalMap(ID3D11DeviceContext *ctx, ID3D11Texture2D *src, UINT flags,
        UINT channel, FLOAT amplitude, ID3D11Texture2D *dst)
{
    FIXME("ctx %p, src %p, flags %#x, channel %#x, amplitude %f, dst %p stub!\n",
            ctx, src, flags, channel, amplitude, dst);
    if (!ctx || !src || !dst)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX11SHProjectCubeMap(ID3D11DeviceContext *ctx, UINT order, ID3D11Texture2D *cube_map,
        FLOAT *rout, FLOAT *gout, FLOAT *bout)
{
    FIXME("ctx %p, order %u, cube_map %p, rout %p, gout %p, bout %p stub!\n",
            ctx, order, cube_map, rout, gout, bout);
    if (!ctx || !cube_map)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX11CreateThreadPump(UINT io_threads, UINT proc_threads, ID3DX11ThreadPump **pump)
{
    FIXME("io_threads %u, proc_threads %u, pump %p stub!\n", io_threads, proc_threads, pump);
    if (!pump)
        return E_INVALIDARG;
    *pump = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX11CreateAsyncCompilerProcessor(const char *filename, const D3D10_SHADER_MACRO *defines,
        ID3D10Include *include, const char *entrypoint, const char *profile, UINT flags1, UINT flags2,
        ID3D10Blob **compiled_shader, ID3D10Blob **error_buffer, ID3DX11DataProcessor **processor)
{
    FIXME("filename %s, entrypoint %s, profile %s, processor %p stub!\n",
            debugstr_a(filename), debugstr_a(entrypoint), debugstr_a(profile), processor);
    if (!processor)
        return E_INVALIDARG;
    *processor = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX11CreateAsyncShaderPreprocessProcessor(const char *filename, const D3D10_SHADER_MACRO *defines,
        ID3D10Include *include, ID3D10Blob **shader_text, ID3D10Blob **error_buffer, ID3DX11DataProcessor **processor)
{
    FIXME("filename %s, processor %p stub!\n", debugstr_a(filename), processor);
    if (!processor)
        return E_INVALIDARG;
    *processor = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX11CreateAsyncShaderResourceViewProcessor(ID3D11Device *device,
        D3DX11_IMAGE_LOAD_INFO *load_info, ID3DX11DataProcessor **processor)
{
    FIXME("device %p, load_info %p, processor %p stub!\n", device, load_info, processor);
    if (!processor)
        return E_INVALIDARG;
    *processor = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX11CreateAsyncTextureInfoProcessor(D3DX11_IMAGE_INFO *image_info, ID3DX11DataProcessor **processor)
{
    FIXME("image_info %p, processor %p stub!\n", image_info, processor);
    if (!processor)
        return E_INVALIDARG;
    *processor = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX11CreateAsyncTextureProcessor(ID3D11Device *device,
        D3DX11_IMAGE_LOAD_INFO *load_info, ID3DX11DataProcessor **processor)
{
    FIXME("device %p, load_info %p, processor %p stub!\n", device, load_info, processor);
    if (!processor)
        return E_INVALIDARG;
    *processor = NULL;
    return E_NOTIMPL;
}
