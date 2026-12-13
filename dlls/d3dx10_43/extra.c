/*
 * D3DX10 extra entry points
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

#include "d3dx10.h"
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
        return D3DX10_ERR_INVALID_DATA;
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
        return D3DX10_ERR_INVALID_DATA;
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

HRESULT WINAPI D3DX10CompileFromFileA(const char *filename, const D3D10_SHADER_MACRO *defines,
        ID3D10Include *include, const char *entrypoint, const char *profile, UINT flags1, UINT flags2,
        ID3DX10ThreadPump *pump, ID3D10Blob **shader, ID3D10Blob **error_msgs, HRESULT *hresult)
{
    HANDLE file;
    void *data;
    SIZE_T size;
    HRESULT hr;

    TRACE("filename %s, entrypoint %s, profile %s.\n", debugstr_a(filename), debugstr_a(entrypoint), debugstr_a(profile));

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

    hr = D3DX10CompileFromMemory(data, size, filename, defines, include, entrypoint, profile,
            flags1, flags2, pump, shader, error_msgs, hresult);
    free(data);
    return hr;
}

HRESULT WINAPI D3DX10CompileFromFileW(const WCHAR *filename, const D3D10_SHADER_MACRO *defines,
        ID3D10Include *include, const char *entrypoint, const char *profile, UINT flags1, UINT flags2,
        ID3DX10ThreadPump *pump, ID3D10Blob **shader, ID3D10Blob **error_msgs, HRESULT *hresult)
{
    HANDLE file;
    void *data;
    SIZE_T size;
    HRESULT hr;

    TRACE("filename %s, entrypoint %s, profile %s.\n", debugstr_w(filename), debugstr_a(entrypoint), debugstr_a(profile));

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

    hr = D3DX10CompileFromMemory(data, size, NULL, defines, include, entrypoint, profile,
            flags1, flags2, pump, shader, error_msgs, hresult);
    free(data);
    return hr;
}

HRESULT WINAPI D3DX10CompileFromResourceA(HMODULE module, const char *resource, const char *filename,
        const D3D10_SHADER_MACRO *defines, ID3D10Include *include, const char *entrypoint, const char *profile,
        UINT flags1, UINT flags2, ID3DX10ThreadPump *pump, ID3D10Blob **shader, ID3D10Blob **error_msgs,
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
    return D3DX10CompileFromMemory(data, size, filename, defines, include, entrypoint, profile,
            flags1, flags2, pump, shader, error_msgs, hresult);
}

HRESULT WINAPI D3DX10CompileFromResourceW(HMODULE module, const WCHAR *resource, const WCHAR *filename,
        const D3D10_SHADER_MACRO *defines, ID3D10Include *include, const char *entrypoint, const char *profile,
        UINT flags1, UINT flags2, ID3DX10ThreadPump *pump, ID3D10Blob **shader, ID3D10Blob **error_msgs,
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
    return D3DX10CompileFromMemory(data, size, NULL, defines, include, entrypoint, profile,
            flags1, flags2, pump, shader, error_msgs, hresult);
}

HRESULT WINAPI D3DX10PreprocessShaderFromFileA(const char *filename, const D3D10_SHADER_MACRO *defines,
        ID3D10Include *include, ID3DX10ThreadPump *pump, ID3D10Blob **shader_text, ID3D10Blob **error_msgs,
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

    hr = D3DX10PreprocessShaderFromMemory(data, size, filename, defines, include, pump, shader_text, error_msgs, hresult);
    free(data);
    return hr;
}

HRESULT WINAPI D3DX10PreprocessShaderFromFileW(const WCHAR *filename, const D3D10_SHADER_MACRO *defines,
        ID3D10Include *include, ID3DX10ThreadPump *pump, ID3D10Blob **shader_text, ID3D10Blob **error_msgs,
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

    hr = D3DX10PreprocessShaderFromMemory(data, size, NULL, defines, include, pump, shader_text, error_msgs, hresult);
    free(data);
    return hr;
}

HRESULT WINAPI D3DX10PreprocessShaderFromResourceA(HMODULE module, const char *resource, const char *filename,
        const D3D10_SHADER_MACRO *defines, ID3D10Include *include, ID3DX10ThreadPump *pump,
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
    return D3DX10PreprocessShaderFromMemory(data, size, filename, defines, include, pump, shader_text, error_msgs, hresult);
}

HRESULT WINAPI D3DX10PreprocessShaderFromResourceW(HMODULE module, const WCHAR *resource, const WCHAR *filename,
        const D3D10_SHADER_MACRO *defines, ID3D10Include *include, ID3DX10ThreadPump *pump,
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
    return D3DX10PreprocessShaderFromMemory(data, size, NULL, defines, include, pump, shader_text, error_msgs, hresult);
}

HRESULT WINAPI D3DX10CreateEffectPoolFromResourceA(HMODULE module, const char *resource, const char *filename,
        const D3D10_SHADER_MACRO *defines, ID3D10Include *include, const char *profile, UINT hlsl_flags,
        UINT fx_flags, ID3D10Device *device, ID3DX10ThreadPump *pump, ID3D10EffectPool **effect_pool,
        ID3D10Blob **errors, HRESULT *hresult)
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
    return D3DX10CreateEffectPoolFromMemory(data, size, filename, defines, include, profile,
            hlsl_flags, fx_flags, device, pump, effect_pool, errors, hresult);
}

HRESULT WINAPI D3DX10CreateEffectPoolFromResourceW(HMODULE module, const WCHAR *resource, const WCHAR *filename,
        const D3D10_SHADER_MACRO *defines, ID3D10Include *include, const char *profile, UINT hlsl_flags,
        UINT fx_flags, ID3D10Device *device, ID3DX10ThreadPump *pump, ID3D10EffectPool **effect_pool,
        ID3D10Blob **errors, HRESULT *hresult)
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
    return D3DX10CreateEffectPoolFromMemory(data, size, NULL, defines, include, profile,
            hlsl_flags, fx_flags, device, pump, effect_pool, errors, hresult);
}

HRESULT WINAPI D3DX10CreateShaderResourceViewFromMemory(ID3D10Device *device, const void *src_data,
        SIZE_T src_data_size, D3DX10_IMAGE_LOAD_INFO *load_info, ID3DX10ThreadPump *pump,
        ID3D10ShaderResourceView **srv, HRESULT *hresult)
{
    ID3D10Resource *resource = NULL;
    HRESULT hr;

    TRACE("device %p, src_data %p, src_data_size %Iu, srv %p.\n", device, src_data, src_data_size, srv);

    if (!device || !srv)
        return E_INVALIDARG;
    *srv = NULL;

    hr = D3DX10CreateTextureFromMemory(device, src_data, src_data_size, load_info, pump, &resource, hresult);
    if (FAILED(hr))
        return hr;

    hr = ID3D10Device_CreateShaderResourceView(device, resource, NULL, srv);
    ID3D10Resource_Release(resource);
    if (hresult) *hresult = hr;
    return hr;
}

HRESULT WINAPI D3DX10CreateShaderResourceViewFromFileA(ID3D10Device *device, const char *filename,
        D3DX10_IMAGE_LOAD_INFO *load_info, ID3DX10ThreadPump *pump, ID3D10ShaderResourceView **srv,
        HRESULT *hresult)
{
    ID3D10Resource *resource = NULL;
    HRESULT hr;

    if (!device || !srv)
        return E_INVALIDARG;
    *srv = NULL;

    hr = D3DX10CreateTextureFromFileA(device, filename, load_info, pump, &resource, hresult);
    if (FAILED(hr))
        return hr;

    hr = ID3D10Device_CreateShaderResourceView(device, resource, NULL, srv);
    ID3D10Resource_Release(resource);
    if (hresult) *hresult = hr;
    return hr;
}

HRESULT WINAPI D3DX10CreateShaderResourceViewFromFileW(ID3D10Device *device, const WCHAR *filename,
        D3DX10_IMAGE_LOAD_INFO *load_info, ID3DX10ThreadPump *pump, ID3D10ShaderResourceView **srv,
        HRESULT *hresult)
{
    ID3D10Resource *resource = NULL;
    HRESULT hr;

    if (!device || !srv)
        return E_INVALIDARG;
    *srv = NULL;

    hr = D3DX10CreateTextureFromFileW(device, filename, load_info, pump, &resource, hresult);
    if (FAILED(hr))
        return hr;

    hr = ID3D10Device_CreateShaderResourceView(device, resource, NULL, srv);
    ID3D10Resource_Release(resource);
    if (hresult) *hresult = hr;
    return hr;
}

HRESULT WINAPI D3DX10CreateShaderResourceViewFromResourceA(ID3D10Device *device, HMODULE module,
        const char *resource_name, D3DX10_IMAGE_LOAD_INFO *load_info, ID3DX10ThreadPump *pump,
        ID3D10ShaderResourceView **srv, HRESULT *hresult)
{
    ID3D10Resource *resource = NULL;
    HRESULT hr;

    if (!device || !srv)
        return E_INVALIDARG;
    *srv = NULL;

    hr = D3DX10CreateTextureFromResourceA(device, module, resource_name, load_info, pump, &resource, hresult);
    if (FAILED(hr))
        return hr;

    hr = ID3D10Device_CreateShaderResourceView(device, resource, NULL, srv);
    ID3D10Resource_Release(resource);
    if (hresult) *hresult = hr;
    return hr;
}

HRESULT WINAPI D3DX10CreateShaderResourceViewFromResourceW(ID3D10Device *device, HMODULE module,
        const WCHAR *resource_name, D3DX10_IMAGE_LOAD_INFO *load_info, ID3DX10ThreadPump *pump,
        ID3D10ShaderResourceView **srv, HRESULT *hresult)
{
    ID3D10Resource *resource = NULL;
    HRESULT hr;

    if (!device || !srv)
        return E_INVALIDARG;
    *srv = NULL;

    hr = D3DX10CreateTextureFromResourceW(device, module, resource_name, load_info, pump, &resource, hresult);
    if (FAILED(hr))
        return hr;

    hr = ID3D10Device_CreateShaderResourceView(device, resource, NULL, srv);
    ID3D10Resource_Release(resource);
    if (hresult) *hresult = hr;
    return hr;
}

HRESULT WINAPI D3DX10ComputeNormalMap(ID3D10Texture2D *src, UINT flags, UINT channel,
        FLOAT amplitude, ID3D10Texture2D *dst)
{
    FIXME("src %p, flags %#x, channel %#x, amplitude %f, dst %p stub!\n", src, flags, channel, amplitude, dst);
    if (!src || !dst)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX10SHProjectCubeMap(UINT order, ID3D10Texture2D *cube_map,
        FLOAT *rout, FLOAT *gout, FLOAT *bout)
{
    FIXME("order %u, cube_map %p, rout %p, gout %p, bout %p stub!\n", order, cube_map, rout, gout, bout);
    if (!cube_map)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX10CreateSkinInfo(void **skin_info)
{
    FIXME("skin_info %p stub!\n", skin_info);
    if (!skin_info)
        return E_INVALIDARG;
    *skin_info = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX10SaveTextureToFileA(ID3D10Resource *src, D3DX10_IMAGE_FILE_FORMAT format, const char *file)
{
    FIXME("src %p, format %u, file %s stub!\n", src, format, debugstr_a(file));
    if (!src || !file)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX10SaveTextureToFileW(ID3D10Resource *src, D3DX10_IMAGE_FILE_FORMAT format, const WCHAR *file)
{
    FIXME("src %p, format %u, file %s stub!\n", src, format, debugstr_w(file));
    if (!src || !file)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX10SaveTextureToMemory(ID3D10Resource *src, D3DX10_IMAGE_FILE_FORMAT format,
        ID3D10Blob **dest_buf, UINT flags)
{
    FIXME("src %p, format %u, dest_buf %p, flags %#x stub!\n", src, format, dest_buf, flags);
    if (!src || !dest_buf)
        return E_INVALIDARG;
    *dest_buf = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX10CreateAsyncCompilerProcessor(const char *filename, const D3D10_SHADER_MACRO *defines,
        ID3D10Include *include, const char *entrypoint, const char *profile, UINT flags1, UINT flags2,
        ID3D10Blob **compiled_shader, ID3D10Blob **error_buffer, ID3DX10DataProcessor **processor)
{
    FIXME("filename %s, entrypoint %s, profile %s, processor %p stub!\n",
            debugstr_a(filename), debugstr_a(entrypoint), debugstr_a(profile), processor);
    if (!processor)
        return E_INVALIDARG;
    *processor = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX10CreateAsyncEffectCreateProcessor(const char *filename, const D3D10_SHADER_MACRO *defines,
        ID3D10Include *include, const char *profile, UINT flags1, UINT flags2, ID3D10Device *device,
        ID3D10EffectPool *pool, ID3D10Blob **error_buffer, ID3DX10DataProcessor **processor)
{
    FIXME("filename %s, profile %s, device %p, processor %p stub!\n",
            debugstr_a(filename), debugstr_a(profile), device, processor);
    if (!processor)
        return E_INVALIDARG;
    *processor = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX10CreateAsyncEffectPoolCreateProcessor(const char *filename, const D3D10_SHADER_MACRO *defines,
        ID3D10Include *include, const char *profile, UINT flags1, UINT flags2, ID3D10Device *device,
        ID3D10Blob **error_buffer, ID3DX10DataProcessor **processor)
{
    FIXME("filename %s, profile %s, device %p, processor %p stub!\n",
            debugstr_a(filename), debugstr_a(profile), device, processor);
    if (!processor)
        return E_INVALIDARG;
    *processor = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX10CreateAsyncShaderPreprocessProcessor(const char *filename, const D3D10_SHADER_MACRO *defines,
        ID3D10Include *include, ID3D10Blob **shader_text, ID3D10Blob **error_buffer, ID3DX10DataProcessor **processor)
{
    FIXME("filename %s, processor %p stub!\n", debugstr_a(filename), processor);
    if (!processor)
        return E_INVALIDARG;
    *processor = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX10CreateAsyncShaderResourceViewProcessor(ID3D10Device *device,
        D3DX10_IMAGE_LOAD_INFO *load_info, ID3DX10DataProcessor **processor)
{
    FIXME("device %p, load_info %p, processor %p stub!\n", device, load_info, processor);
    if (!processor)
        return E_INVALIDARG;
    *processor = NULL;
    return E_NOTIMPL;
}

FLOAT * WINAPI D3DXSHMultiply5(FLOAT *out, const FLOAT *a, const FLOAT *b)
{
    FIXME("out %p, a %p, b %p stub!\n", out, a, b);
    if (!out || !a || !b)
        return NULL;
    memset(out, 0, 25 * sizeof(FLOAT));
    return out;
}

FLOAT * WINAPI D3DXSHMultiply6(FLOAT *out, const FLOAT *a, const FLOAT *b)
{
    FIXME("out %p, a %p, b %p stub!\n", out, a, b);
    if (!out || !a || !b)
        return NULL;
    memset(out, 0, 36 * sizeof(FLOAT));
    return out;
}
