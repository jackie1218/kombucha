/*
 * OpenCL.dll proxy for native OpenCL implementation.
 *
 * Copyright 2010 Peter Urbanec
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

#include "opencl_private.h"
#include "opencl_types.h"
#include "unixlib.h"
#include "wine/wgl.h"

WINE_DEFAULT_DEBUG_CHANNEL(opencl);

static cl_int filter_extensions( const char *unix_exts, SIZE_T size, char *win_exts, size_t *ret_size )
{
    char *p = win_exts;
    const char *ext;
    SIZE_T win_size;

    TRACE( "got host extension string %s\n", debugstr_a( unix_exts ) );

    ext = unix_exts;
    win_size = 0;
    while (*ext)
    {
        const char *end = strchr( ext, ' ' );

        if (!end) end = ext + strlen( ext );

        if (extension_is_supported( ext, end - ext ))
            win_size += strlen( ext ) + 1;

        if (*end == ' ') ++end;
        ext = end;
    }

    if (ret_size) *ret_size = win_size;
    if (!win_exts) return CL_SUCCESS;
    if (size < win_size) return CL_INVALID_VALUE;

    win_exts[0] = 0;
    ext = unix_exts;
    while (*ext)
    {
        const char *end = strchr( ext, ' ' );
        size_t len;

        if (!end) end = ext + strlen( ext );
        len = end - ext;

        if (extension_is_supported( ext, len ))
        {
            if (p != win_exts) *p++ = ' ';
            memcpy( p, ext, len );
            p += len;
        }

        if (*end == ' ') ++end;
        ext = end;
    }
    *p = 0;

    TRACE( "returning extension string %s\n", debugstr_a(win_exts) );

    return CL_SUCCESS;
}

cl_int WINAPI clGetPlatformInfo( cl_platform_id platform, cl_platform_info name,
                                 SIZE_T size, void *value, size_t *ret_size )
{
    cl_int ret;

    TRACE( "(%p, %#x, %Id, %p, %p)\n", platform, name, size, value, ret_size );

    if (name == CL_PLATFORM_EXTENSIONS)
    {
        size_t unix_size;
        char *unix_exts;
        struct clGetPlatformInfo_params params = { platform, name, 0, NULL, &unix_size };

        ret = OPENCL_CALL( clGetPlatformInfo, &params );
        if (ret != CL_SUCCESS)
            return ret;

        if (!(unix_exts = malloc( unix_size )))
            return CL_OUT_OF_HOST_MEMORY;
        params.param_value_size = unix_size;
        params.param_value = unix_exts;
        params.param_value_size_ret = NULL;
        ret = OPENCL_CALL( clGetPlatformInfo, &params );
        if (ret != CL_SUCCESS)
        {
            free( unix_exts );
            return ret;
        }

        ret = filter_extensions( unix_exts, size, value, ret_size );

        free( unix_exts );
    }
    else
    {
        struct clGetPlatformInfo_params params = { platform, name, size, value, ret_size };
        ret = OPENCL_CALL( clGetPlatformInfo, &params );
    }

    return ret;
}


cl_int WINAPI clGetDeviceInfo( cl_device_id device, cl_device_info name,
                               SIZE_T size, void *value, size_t *ret_size )
{
    cl_int ret;

    TRACE( "(%p, %#x, %Id, %p, %p)\n", device, name, size, value, ret_size );

    if (name == CL_DEVICE_EXTENSIONS)
    {
        size_t unix_size;
        char *unix_exts;
        struct clGetDeviceInfo_params params = { device, name, 0, NULL, &unix_size };

        ret = OPENCL_CALL( clGetDeviceInfo, &params );
        if (ret != CL_SUCCESS)
            return ret;

        if (!(unix_exts = malloc( unix_size )))
            return CL_OUT_OF_HOST_MEMORY;
        params.param_value_size = unix_size;
        params.param_value = unix_exts;
        params.param_value_size_ret = NULL;
        ret = OPENCL_CALL( clGetDeviceInfo, &params );
        if (ret != CL_SUCCESS)
        {
            free( unix_exts );
            return ret;
        }

        ret = filter_extensions( unix_exts, size, value, ret_size );

        free( unix_exts );
    }
    else
    {
        struct clGetDeviceInfo_params params = { device, name, size, value, ret_size };
        ret = OPENCL_CALL( clGetDeviceInfo, &params );
    }

    /* Filter out the CL_EXEC_NATIVE_KERNEL flag */
    if (name == CL_DEVICE_EXECUTION_CAPABILITIES)
    {
        cl_device_exec_capabilities *caps = value;
        *caps &= ~CL_EXEC_NATIVE_KERNEL;
    }

    return ret;
}


void * WINAPI clGetExtensionFunctionAddress( const char *func_name )
{
    void * ret = 0;
    TRACE("(%s)\n",func_name);
#if 0
    ret = clGetExtensionFunctionAddress(func_name);
#else
    FIXME("extensions not implemented\n");
#endif
    TRACE("(%s)=%p\n",func_name, ret);
    return ret;
}


cl_int WINAPI clSetCommandQueueProperty( cl_command_queue command_queue, cl_command_queue_properties properties,
        cl_bool enable, cl_command_queue_properties *old_properties )
{
    FIXME( "(%p, %s, %u, %p) deprecated\n", command_queue, wine_dbgstr_longlong(properties), enable, old_properties );
    return CL_INVALID_QUEUE_PROPERTIES;
}


void * WINAPI clGetExtensionFunctionAddressForPlatform( cl_platform_id platform, const char *func_name )
{
    FIXME( "(%p, %s) stub!\n", platform, debugstr_a(func_name) );
    return NULL;
}


cl_mem WINAPI clCreateFromGLBuffer( cl_context *context, cl_mem_flags flags, GLuint bufobj, int *errcode_ret )
{
    FIXME( "(%p, %s, %u, %p) stub!\n", context, wine_dbgstr_longlong(flags), bufobj, errcode_ret );
    return NULL;
}


cl_mem WINAPI clCreateFromGLRenderbuffer( cl_context *context,
        cl_mem_flags flags, GLuint renderbuffer, int *errcode_ret )
{
    FIXME( "(%p, %s, %u, %p) stub!\n", context, wine_dbgstr_longlong(flags), renderbuffer, errcode_ret );
    return NULL;
}


cl_mem WINAPI clCreateFromGLTexture( cl_context *context, cl_mem_flags flags,
        GLenum target, GLint miplevel, GLuint texture, cl_int *errcode_ret )
{
    FIXME( "(%p, %s, %u, %d, %u, %p) stub!\n",
            context, wine_dbgstr_longlong(flags), target, miplevel, texture, errcode_ret );
    return NULL;
}


cl_mem WINAPI clCreateFromGLTexture2D( cl_context *context, cl_mem_flags flags,
        GLenum target, GLint miplevel, GLuint texture, cl_int *errcode_ret )
{
    FIXME( "(%p, %s, %u, %d, %u, %p) stub!\n",
            context, wine_dbgstr_longlong(flags), target, miplevel, texture, errcode_ret );
    return NULL;
}


cl_mem WINAPI clCreateFromGLTexture3D( cl_context *context, cl_mem_flags flags,
        GLenum target, GLint miplevel, GLuint texture, cl_int *errcode_ret )
{
    FIXME( "(%p, %s, %u, %d, %u, %p) stub!\n",
            context, wine_dbgstr_longlong(flags), target, miplevel, texture, errcode_ret );
    return NULL;
}


cl_int WINAPI clEnqueueAcquireGLObjects( cl_command_queue queue, cl_uint num_objects, const cl_mem *mem_objects,
        cl_uint num_events_in_wait_list, const cl_event *event_wait_list, cl_event *event )
{
    FIXME( "(%p, %u, %p, %u, %p, %p) stub!\n",
            queue, num_objects, mem_objects, num_events_in_wait_list, event_wait_list, event );
    return CL_INVALID_DEVICE;
}


cl_int WINAPI clEnqueueReleaseGLObjects( cl_command_queue queue, cl_uint num_objects, const cl_mem *mem_objects,
        cl_uint num_events_in_wait_list, const cl_event *event_wait_list, cl_event *event )
{
    FIXME( "(%p, %u, %p, %u, %p, %p) stub!\n",
            queue, num_objects, mem_objects, num_events_in_wait_list, event_wait_list, event );
    return CL_INVALID_DEVICE;
}


cl_int WINAPI clGetGLObjectInfo( cl_mem memobj, cl_gl_object_type *gl_object_type, GLuint *gl_object_name )
{
    FIXME( "(%p, %p, %p) stub!\n", memobj, gl_object_type, gl_object_name );
    return CL_INVALID_DEVICE;
}


cl_int WINAPI clGetGLTextureInfo( cl_mem memobj, cl_gl_texture_info param_name,
        size_t param_value_size, void *param_value, size_t param_value_size_ret )
{
    FIXME( "(%p, %#x, %Iu, %p, %Iu) stub!\n",
            memobj, param_name, param_value_size, param_value, param_value_size_ret );
    return CL_INVALID_DEVICE;
}


BOOL WINAPI DllMain( HINSTANCE instance, DWORD reason, void *reserved )
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls( instance );
        return !__wine_init_unix_call();
    }
    return TRUE;
}

/* OpenCL 2.0 / 2.1 / 3.0 exports */

extern cl_mem WINAPI clCreateBuffer( cl_context, cl_mem_flags, size_t, void *, cl_int * );
extern cl_command_queue WINAPI clCreateCommandQueue( cl_context, cl_device_id, cl_command_queue_properties, cl_int * );
extern cl_mem WINAPI clCreateImage( cl_context, cl_mem_flags, const cl_image_format *, const cl_image_desc *, void *, cl_int * );
extern cl_sampler WINAPI clCreateSampler( cl_context, cl_bool, cl_addressing_mode, cl_filter_mode, cl_int * );

cl_kernel WINAPI clCloneKernel( cl_kernel source_kernel, cl_int *errcode_ret )
{
    FIXME( "(%p, %p) stub!\n", source_kernel, errcode_ret );
    if (errcode_ret) *errcode_ret = source_kernel ? CL_INVALID_OPERATION : CL_INVALID_KERNEL;
    return NULL;
}

cl_mem WINAPI clCreateBufferWithProperties( cl_context context, const cl_ulong *properties,
        cl_mem_flags flags, size_t size, void *host_ptr, cl_int *errcode_ret )
{
    TRACE( "(%p, %p, %#I64x, %Iu, %p, %p)\n", context, properties, flags, size, host_ptr, errcode_ret );
    if (properties && properties[0])
    {
        FIXME( "non-empty buffer properties unsupported\n" );
        if (errcode_ret) *errcode_ret = CL_INVALID_PROPERTY;
        return NULL;
    }
    return clCreateBuffer( context, flags, size, host_ptr, errcode_ret );
}

cl_command_queue WINAPI clCreateCommandQueueWithProperties( cl_context context, cl_device_id device,
        const cl_ulong *properties, cl_int *errcode_ret )
{
    cl_command_queue_properties queue_props = 0;

    TRACE( "(%p, %p, %p, %p)\n", context, device, properties, errcode_ret );
    if (properties)
    {
        size_t i = 0;
        while (properties[i])
        {
            if (properties[i] == CL_QUEUE_PROPERTIES)
                queue_props = properties[i + 1];
            i += 2;
        }
    }
    return clCreateCommandQueue( context, device, queue_props, errcode_ret );
}

cl_mem WINAPI clCreateImageWithProperties( cl_context context, const cl_ulong *properties,
        cl_mem_flags flags, const cl_image_format *image_format, const cl_image_desc *image_desc,
        void *host_ptr, cl_int *errcode_ret )
{
    TRACE( "(%p, %p, %#I64x, %p, %p, %p, %p)\n",
            context, properties, flags, image_format, image_desc, host_ptr, errcode_ret );
    if (properties && properties[0])
    {
        FIXME( "non-empty image properties unsupported\n" );
        if (errcode_ret) *errcode_ret = CL_INVALID_PROPERTY;
        return NULL;
    }
    return clCreateImage( context, flags, image_format, image_desc, host_ptr, errcode_ret );
}

cl_mem WINAPI clCreatePipe( cl_context context, cl_mem_flags flags, cl_uint pipe_packet_size,
        cl_uint pipe_max_packets, const INT_PTR *properties, cl_int *errcode_ret )
{
    FIXME( "(%p, %#I64x, %u, %u, %p, %p) stub!\n",
            context, flags, pipe_packet_size, pipe_max_packets, properties, errcode_ret );
    if (errcode_ret) *errcode_ret = context ? CL_INVALID_OPERATION : CL_INVALID_CONTEXT;
    return NULL;
}

cl_program WINAPI clCreateProgramWithIL( cl_context context, const void *il, size_t length,
        cl_int *errcode_ret )
{
    FIXME( "(%p, %p, %Iu, %p) stub!\n", context, il, length, errcode_ret );
    if (errcode_ret) *errcode_ret = context ? CL_INVALID_OPERATION : CL_INVALID_CONTEXT;
    return NULL;
}

cl_sampler WINAPI clCreateSamplerWithProperties( cl_context context, const cl_ulong *properties,
        cl_int *errcode_ret )
{
    cl_bool normalized_coords = CL_TRUE;
    cl_addressing_mode addressing_mode = CL_ADDRESS_CLAMP;
    cl_filter_mode filter_mode = CL_FILTER_NEAREST;

    TRACE( "(%p, %p, %p)\n", context, properties, errcode_ret );
    if (properties)
    {
        size_t i = 0;
        while (properties[i])
        {
            switch (properties[i])
            {
            case CL_SAMPLER_NORMALIZED_COORDS:
                normalized_coords = (cl_bool)properties[i + 1];
                break;
            case CL_SAMPLER_ADDRESSING_MODE:
                addressing_mode = (cl_addressing_mode)properties[i + 1];
                break;
            case CL_SAMPLER_FILTER_MODE:
                filter_mode = (cl_filter_mode)properties[i + 1];
                break;
            default:
                break;
            }
            i += 2;
        }
    }
    return clCreateSampler( context, normalized_coords, addressing_mode, filter_mode, errcode_ret );
}

void * WINAPI clSVMAlloc( cl_context context, cl_mem_flags flags, size_t size, cl_uint alignment )
{
    TRACE( "(%p, %#I64x, %Iu, %u)\n", context, flags, size, alignment );
    if (!context || !size)
        return NULL;
    return calloc( 1, size );
}

void WINAPI clSVMFree( cl_context context, void *svm_pointer )
{
    TRACE( "(%p, %p)\n", context, svm_pointer );
    free( svm_pointer );
}

cl_int WINAPI clEnqueueSVMFree( cl_command_queue command_queue, cl_uint num_svm_pointers,
        void **svm_pointers, void (WINAPI *pfn_free_func)(cl_command_queue, cl_uint, void **, void *),
        void *user_data, cl_uint num_events_in_wait_list, const cl_event *event_wait_list,
        cl_event *event )
{
    cl_uint i;

    TRACE( "(%p, %u, %p, %p, %p, %u, %p, %p)\n", command_queue, num_svm_pointers, svm_pointers,
            pfn_free_func, user_data, num_events_in_wait_list, event_wait_list, event );

    if (!command_queue)
        return CL_INVALID_COMMAND_QUEUE;
    if (num_svm_pointers && !svm_pointers)
        return CL_INVALID_VALUE;

    if (pfn_free_func)
        pfn_free_func( command_queue, num_svm_pointers, svm_pointers, user_data );
    else
        for (i = 0; i < num_svm_pointers; ++i) free( svm_pointers[i] );

    if (event) *event = NULL;
    return CL_SUCCESS;
}

cl_int WINAPI clEnqueueSVMMap( cl_command_queue command_queue, cl_bool blocking_map,
        cl_map_flags flags, void *svm_ptr, size_t size, cl_uint num_events_in_wait_list,
        const cl_event *event_wait_list, cl_event *event )
{
    TRACE( "(%p, %u, %#I64x, %p, %Iu, %u, %p, %p)\n", command_queue, blocking_map, flags,
            svm_ptr, size, num_events_in_wait_list, event_wait_list, event );
    if (!command_queue)
        return CL_INVALID_COMMAND_QUEUE;
    if (!svm_ptr || !size)
        return CL_INVALID_VALUE;
    if (event) *event = NULL;
    return CL_SUCCESS;
}

cl_int WINAPI clEnqueueSVMUnmap( cl_command_queue command_queue, void *svm_ptr,
        cl_uint num_events_in_wait_list, const cl_event *event_wait_list, cl_event *event )
{
    TRACE( "(%p, %p, %u, %p, %p)\n", command_queue, svm_ptr, num_events_in_wait_list, event_wait_list, event );
    if (!command_queue)
        return CL_INVALID_COMMAND_QUEUE;
    if (!svm_ptr)
        return CL_INVALID_VALUE;
    if (event) *event = NULL;
    return CL_SUCCESS;
}

cl_int WINAPI clEnqueueSVMMemcpy( cl_command_queue command_queue, cl_bool blocking_copy,
        void *dst_ptr, const void *src_ptr, size_t size, cl_uint num_events_in_wait_list,
        const cl_event *event_wait_list, cl_event *event )
{
    TRACE( "(%p, %u, %p, %p, %Iu, %u, %p, %p)\n", command_queue, blocking_copy, dst_ptr, src_ptr,
            size, num_events_in_wait_list, event_wait_list, event );
    if (!command_queue)
        return CL_INVALID_COMMAND_QUEUE;
    if (!dst_ptr || !src_ptr)
        return CL_INVALID_VALUE;
    memcpy( dst_ptr, src_ptr, size );
    if (event) *event = NULL;
    return CL_SUCCESS;
}

cl_int WINAPI clEnqueueSVMMemFill( cl_command_queue command_queue, void *svm_ptr,
        const void *pattern, size_t pattern_size, size_t size, cl_uint num_events_in_wait_list,
        const cl_event *event_wait_list, cl_event *event )
{
    size_t offset;

    TRACE( "(%p, %p, %p, %Iu, %Iu, %u, %p, %p)\n", command_queue, svm_ptr, pattern,
            pattern_size, size, num_events_in_wait_list, event_wait_list, event );
    if (!command_queue)
        return CL_INVALID_COMMAND_QUEUE;
    if (!svm_ptr || !pattern || !pattern_size || (size % pattern_size))
        return CL_INVALID_VALUE;
    for (offset = 0; offset < size; offset += pattern_size)
        memcpy( (BYTE *)svm_ptr + offset, pattern, pattern_size );
    if (event) *event = NULL;
    return CL_SUCCESS;
}

cl_int WINAPI clEnqueueSVMMigrateMem( cl_command_queue command_queue, cl_uint num_svm_pointers,
        const void **svm_pointers, const size_t *sizes, cl_mem_migration_flags flags,
        cl_uint num_events_in_wait_list, const cl_event *event_wait_list, cl_event *event )
{
    TRACE( "(%p, %u, %p, %p, %#I64x, %u, %p, %p)\n", command_queue, num_svm_pointers,
            svm_pointers, sizes, flags, num_events_in_wait_list, event_wait_list, event );
    if (!command_queue)
        return CL_INVALID_COMMAND_QUEUE;
    if (num_svm_pointers && !svm_pointers)
        return CL_INVALID_VALUE;
    if (event) *event = NULL;
    return CL_SUCCESS;
}

cl_int WINAPI clGetHostTimer( cl_device_id device, cl_ulong *host_timestamp )
{
    LARGE_INTEGER cnt, freq;

    TRACE( "(%p, %p)\n", device, host_timestamp );
    if (!device)
        return CL_INVALID_DEVICE;
    if (!host_timestamp)
        return CL_INVALID_VALUE;

    QueryPerformanceCounter( &cnt );
    QueryPerformanceFrequency( &freq );
    *host_timestamp = freq.QuadPart ? (cl_ulong)((cnt.QuadPart * 1000000000ULL) / freq.QuadPart) : 0;
    return CL_SUCCESS;
}

cl_int WINAPI clGetDeviceAndHostTimer( cl_device_id device, cl_ulong *device_timestamp,
        cl_ulong *host_timestamp )
{
    cl_ulong ts = 0;
    cl_int ret;

    TRACE( "(%p, %p, %p)\n", device, device_timestamp, host_timestamp );
    if (!device_timestamp || !host_timestamp)
        return CL_INVALID_VALUE;

    ret = clGetHostTimer( device, &ts );
    if (ret == CL_SUCCESS)
    {
        *device_timestamp = ts;
        *host_timestamp = ts;
    }
    return ret;
}

cl_int WINAPI clGetKernelSubGroupInfo( cl_kernel kernel, cl_device_id device, cl_uint param_name,
        size_t input_value_size, const void *input_value, size_t param_value_size,
        void *param_value, size_t *param_value_size_ret )
{
    FIXME( "(%p, %p, %#x, %Iu, %p, %Iu, %p, %p) stub!\n", kernel, device, param_name,
            input_value_size, input_value, param_value_size, param_value, param_value_size_ret );
    return kernel ? CL_INVALID_OPERATION : CL_INVALID_KERNEL;
}

cl_int WINAPI clGetPipeInfo( cl_mem pipe, cl_uint param_name, size_t param_value_size,
        void *param_value, size_t *param_value_size_ret )
{
    FIXME( "(%p, %#x, %Iu, %p, %p) stub!\n",
            pipe, param_name, param_value_size, param_value, param_value_size_ret );
    return pipe ? CL_INVALID_MEM_OBJECT : CL_INVALID_MEM_OBJECT;
}

cl_int WINAPI clSetContextDestructorCallback( cl_context context,
        void (WINAPI *pfn_notify)(cl_context, void *), void *user_data )
{
    FIXME( "(%p, %p, %p) stub!\n", context, pfn_notify, user_data );
    if (!context) return CL_INVALID_CONTEXT;
    if (!pfn_notify) return CL_INVALID_VALUE;
    return CL_SUCCESS;
}

cl_int WINAPI clSetDefaultDeviceCommandQueue( cl_context context, cl_device_id device,
        cl_command_queue command_queue )
{
    FIXME( "(%p, %p, %p) stub!\n", context, device, command_queue );
    if (!context) return CL_INVALID_CONTEXT;
    if (!device) return CL_INVALID_DEVICE;
    if (!command_queue) return CL_INVALID_COMMAND_QUEUE;
    return CL_INVALID_OPERATION;
}

cl_int WINAPI clSetKernelArgSVMPointer( cl_kernel kernel, cl_uint arg_index, const void *arg_value )
{
    FIXME( "(%p, %u, %p) stub!\n", kernel, arg_index, arg_value );
    if (!kernel) return CL_INVALID_KERNEL;
    return CL_INVALID_OPERATION;
}

cl_int WINAPI clSetKernelExecInfo( cl_kernel kernel, cl_uint param_name, size_t param_value_size,
        const void *param_value )
{
    FIXME( "(%p, %#x, %Iu, %p) stub!\n", kernel, param_name, param_value_size, param_value );
    if (!kernel) return CL_INVALID_KERNEL;
    if (!param_value) return CL_INVALID_VALUE;
    return CL_SUCCESS;
}

cl_int WINAPI clSetProgramReleaseCallback( cl_program program,
        void (WINAPI *pfn_notify)(cl_program, void *), void *user_data )
{
    FIXME( "(%p, %p, %p) stub!\n", program, pfn_notify, user_data );
    if (!program) return CL_INVALID_PROGRAM;
    if (!pfn_notify) return CL_INVALID_VALUE;
    return CL_SUCCESS;
}

cl_int WINAPI clSetProgramSpecializationConstant( cl_program program, cl_uint spec_id,
        size_t spec_size, const void *spec_value )
{
    FIXME( "(%p, %u, %Iu, %p) stub!\n", program, spec_id, spec_size, spec_value );
    if (!program) return CL_INVALID_PROGRAM;
    if (!spec_value || !spec_size) return CL_INVALID_VALUE;
    return CL_INVALID_OPERATION;
}
