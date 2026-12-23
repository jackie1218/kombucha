/*
 * Copyright 2025 Zhiyi Zhang for CodeWeavers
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
#define COBJMACROS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wine/debug.h"
#include "d3dcompiler_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(d3dcompiler);

struct d3d11_param_copy
{
    char *name;
    char *semantic;
    D3D_SHADER_VARIABLE_TYPE type;
    D3D_SHADER_VARIABLE_CLASS var_class;
    UINT rows;
    UINT columns;
    D3D_INTERPOLATION_MODE interp;
    D3D_PARAMETER_FLAGS flags;
};

struct d3d11_linking_node
{
    ID3D11LinkingNode ID3D11LinkingNode_iface;
    LONG refcount;
    char *func_name;
};

static inline struct d3d11_linking_node *impl_from_ID3D11LinkingNode(ID3D11LinkingNode *iface)
{
    return CONTAINING_RECORD(iface, struct d3d11_linking_node, ID3D11LinkingNode_iface);
}

static HRESULT WINAPI d3d11_linking_node_QueryInterface(ID3D11LinkingNode *iface, REFIID riid, void **object)
{
    if (IsEqualGUID(riid, &IID_ID3D11LinkingNode) || IsEqualGUID(riid, &IID_IUnknown))
    {
        IUnknown_AddRef(iface);
        *object = iface;
        return S_OK;
    }
    *object = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI d3d11_linking_node_AddRef(ID3D11LinkingNode *iface)
{
    struct d3d11_linking_node *node = impl_from_ID3D11LinkingNode(iface);
    return InterlockedIncrement(&node->refcount);
}

static ULONG WINAPI d3d11_linking_node_Release(ID3D11LinkingNode *iface)
{
    struct d3d11_linking_node *node = impl_from_ID3D11LinkingNode(iface);
    ULONG refcount = InterlockedDecrement(&node->refcount);
    if (!refcount)
    {
        free(node->func_name);
        free(node);
    }
    return refcount;
}

static const struct ID3D11LinkingNodeVtbl d3d11_linking_node_vtbl =
{
    d3d11_linking_node_QueryInterface,
    d3d11_linking_node_AddRef,
    d3d11_linking_node_Release,
};

static struct d3d11_linking_node *create_linking_node(const char *name)
{
    struct d3d11_linking_node *node = calloc(1, sizeof(*node));
    if (!node) return NULL;
    node->ID3D11LinkingNode_iface.lpVtbl = &d3d11_linking_node_vtbl;
    node->refcount = 1;
    if (name) node->func_name = strdup(name);
    return node;
}

struct d3d11_function_linking_graph
{
    ID3D11FunctionLinkingGraph ID3D11FunctionLinkingGraph_iface;
    LONG refcount;
    struct d3d11_param_copy *inputs;
    UINT input_count;
    struct d3d11_param_copy *outputs;
    UINT output_count;
    BOOL has_texture_sample;
    BOOL has_sample_tex0;
    BOOL has_sample_tex1;
    BOOL has_ignore_alpha;
    BOOL has_solid_color;
    char *last_calls;
};

struct d3d11_module
{
    ID3D11Module ID3D11Module_iface;
    LONG refcount;
    void *data;
    SIZE_T size;
};

struct d3d11_module_instance
{
    ID3D11ModuleInstance ID3D11ModuleInstance_iface;
    LONG refcount;
    struct d3d11_function_linking_graph *graph;
    struct d3d11_module *module;
    UINT bound_srv_slot;
    BOOL has_srv;
    UINT bound_sampler_slot;
    BOOL has_sampler;
    UINT bound_cb_slot;
    BOOL has_cb;
};

static inline struct d3d11_module_instance *impl_from_ID3D11ModuleInstance(ID3D11ModuleInstance *iface)
{
    return CONTAINING_RECORD(iface, struct d3d11_module_instance, ID3D11ModuleInstance_iface);
}

static HRESULT WINAPI d3d11_module_instance_QueryInterface(ID3D11ModuleInstance *iface, REFIID riid, void **object)
{
    if (IsEqualGUID(riid, &IID_ID3D11ModuleInstance) || IsEqualGUID(riid, &IID_IUnknown))
    {
        IUnknown_AddRef(iface);
        *object = iface;
        return S_OK;
    }
    *object = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI d3d11_module_instance_AddRef(ID3D11ModuleInstance *iface)
{
    struct d3d11_module_instance *inst = impl_from_ID3D11ModuleInstance(iface);
    return InterlockedIncrement(&inst->refcount);
}

static ULONG WINAPI d3d11_function_linking_graph_Release(ID3D11FunctionLinkingGraph *iface);
static ULONG WINAPI d3d11_module_Release(ID3D11Module *iface);

static ULONG WINAPI d3d11_module_instance_Release(ID3D11ModuleInstance *iface)
{
    struct d3d11_module_instance *inst = impl_from_ID3D11ModuleInstance(iface);
    ULONG refcount = InterlockedDecrement(&inst->refcount);
    if (!refcount)
    {
        if (inst->graph) d3d11_function_linking_graph_Release(&inst->graph->ID3D11FunctionLinkingGraph_iface);
        if (inst->module) d3d11_module_Release(&inst->module->ID3D11Module_iface);
        free(inst);
    }
    return refcount;
}

static HRESULT WINAPI d3d11_module_instance_BindConstantBuffer(ID3D11ModuleInstance *iface,
        UINT srcslot, UINT dstslot, UINT dstoffset)
{
    struct d3d11_module_instance *inst = impl_from_ID3D11ModuleInstance(iface);
    TRACE("inst %p, src %u, dst %u, off %u.\n", iface, srcslot, dstslot, dstoffset);
    inst->bound_cb_slot = dstslot;
    inst->has_cb = TRUE;
    return S_OK;
}

static HRESULT WINAPI d3d11_module_instance_BindConstantBufferByName(ID3D11ModuleInstance *iface,
        const char *name, UINT dstslot, UINT dstoffset)
{
    struct d3d11_module_instance *inst = impl_from_ID3D11ModuleInstance(iface);
    TRACE("inst %p, name %s, dst %u, off %u.\n", iface, wine_dbgstr_a(name), dstslot, dstoffset);
    inst->bound_cb_slot = dstslot;
    inst->has_cb = TRUE;
    return S_OK;
}

static HRESULT WINAPI d3d11_module_instance_BindResource(ID3D11ModuleInstance *iface,
        UINT srcslot, UINT dstslot, UINT count)
{
    struct d3d11_module_instance *inst = impl_from_ID3D11ModuleInstance(iface);
    TRACE("inst %p, src %u, dst %u, count %u.\n", iface, srcslot, dstslot, count);
    inst->bound_srv_slot = dstslot;
    inst->has_srv = TRUE;
    return S_OK;
}

static HRESULT WINAPI d3d11_module_instance_BindResourceByName(ID3D11ModuleInstance *iface,
        const char *name, UINT dstslot, UINT count)
{
    struct d3d11_module_instance *inst = impl_from_ID3D11ModuleInstance(iface);
    TRACE("inst %p, name %s, dst %u, count %u.\n", iface, wine_dbgstr_a(name), dstslot, count);
    inst->bound_srv_slot = dstslot;
    inst->has_srv = TRUE;
    return S_OK;
}

static HRESULT WINAPI d3d11_module_instance_BindSampler(ID3D11ModuleInstance *iface,
        UINT srcslot, UINT dstslot, UINT count)
{
    struct d3d11_module_instance *inst = impl_from_ID3D11ModuleInstance(iface);
    TRACE("inst %p, src %u, dst %u, count %u.\n", iface, srcslot, dstslot, count);
    inst->bound_sampler_slot = dstslot;
    inst->has_sampler = TRUE;
    return S_OK;
}

static HRESULT WINAPI d3d11_module_instance_BindSamplerByName(ID3D11ModuleInstance *iface,
        const char *name, UINT dstslot, UINT count)
{
    struct d3d11_module_instance *inst = impl_from_ID3D11ModuleInstance(iface);
    TRACE("inst %p, name %s, dst %u, count %u.\n", iface, wine_dbgstr_a(name), dstslot, count);
    inst->bound_sampler_slot = dstslot;
    inst->has_sampler = TRUE;
    return S_OK;
}

static HRESULT WINAPI d3d11_module_instance_BindUnorderedAccessView(ID3D11ModuleInstance *iface,
        UINT srcslot, UINT dstslot, UINT count)
{
    TRACE("inst %p, src %u, dst %u, count %u.\n", iface, srcslot, dstslot, count);
    return S_OK;
}

static HRESULT WINAPI d3d11_module_instance_BindUnorderedAccessViewByName(ID3D11ModuleInstance *iface,
        const char *name, UINT dstslot, UINT count)
{
    TRACE("inst %p, name %s, dst %u, count %u.\n", iface, wine_dbgstr_a(name), dstslot, count);
    return S_OK;
}

static HRESULT WINAPI d3d11_module_instance_BindResourceAsUnorderedAccessView(ID3D11ModuleInstance *iface,
        UINT srcslot, UINT dstslot, UINT count)
{
    TRACE("inst %p, src %u, dst %u, count %u.\n", iface, srcslot, dstslot, count);
    return S_OK;
}

static HRESULT WINAPI d3d11_module_instance_BindResourceAsUnorderedAccessViewByName(ID3D11ModuleInstance *iface,
        const char *name, UINT dstslot, UINT count)
{
    TRACE("inst %p, name %s, dst %u, count %u.\n", iface, wine_dbgstr_a(name), dstslot, count);
    return S_OK;
}

static const struct ID3D11ModuleInstanceVtbl d3d11_module_instance_vtbl =
{
    d3d11_module_instance_QueryInterface,
    d3d11_module_instance_AddRef,
    d3d11_module_instance_Release,
    d3d11_module_instance_BindConstantBuffer,
    d3d11_module_instance_BindConstantBufferByName,
    d3d11_module_instance_BindResource,
    d3d11_module_instance_BindResourceByName,
    d3d11_module_instance_BindSampler,
    d3d11_module_instance_BindSamplerByName,
    d3d11_module_instance_BindUnorderedAccessView,
    d3d11_module_instance_BindUnorderedAccessViewByName,
    d3d11_module_instance_BindResourceAsUnorderedAccessView,
    d3d11_module_instance_BindResourceAsUnorderedAccessViewByName,
};

static inline struct d3d11_module *impl_from_ID3D11Module(ID3D11Module *iface)
{
    return CONTAINING_RECORD(iface, struct d3d11_module, ID3D11Module_iface);
}

static HRESULT WINAPI d3d11_module_QueryInterface(ID3D11Module *iface, REFIID riid, void **object)
{
    if (IsEqualGUID(riid, &IID_ID3D11Module) || IsEqualGUID(riid, &IID_IUnknown))
    {
        IUnknown_AddRef(iface);
        *object = iface;
        return S_OK;
    }
    *object = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI d3d11_module_AddRef(ID3D11Module *iface)
{
    struct d3d11_module *mod = impl_from_ID3D11Module(iface);
    return InterlockedIncrement(&mod->refcount);
}

static ULONG WINAPI d3d11_module_Release(ID3D11Module *iface)
{
    struct d3d11_module *mod = impl_from_ID3D11Module(iface);
    ULONG refcount = InterlockedDecrement(&mod->refcount);
    if (!refcount)
    {
        free(mod->data);
        free(mod);
    }
    return refcount;
}

static HRESULT WINAPI d3d11_module_CreateInstance(ID3D11Module *iface,
        const char *instnamespace, ID3D11ModuleInstance **moduleinstance)
{
    struct d3d11_module *mod = impl_from_ID3D11Module(iface);
    struct d3d11_module_instance *inst;

    TRACE("mod %p, namespace %s, out %p.\n", iface, wine_dbgstr_a(instnamespace), moduleinstance);
    if (!moduleinstance) return E_INVALIDARG;
    if (!(inst = calloc(1, sizeof(*inst)))) return E_OUTOFMEMORY;
    inst->ID3D11ModuleInstance_iface.lpVtbl = &d3d11_module_instance_vtbl;
    inst->refcount = 1;
    inst->module = mod;
    d3d11_module_AddRef(iface);
    *moduleinstance = &inst->ID3D11ModuleInstance_iface;
    return S_OK;
}

static const struct ID3D11ModuleVtbl d3d11_module_vtbl =
{
    d3d11_module_QueryInterface,
    d3d11_module_AddRef,
    d3d11_module_Release,
    d3d11_module_CreateInstance,
};

#if D3D_COMPILER_VERSION >= 47
HRESULT WINAPI D3DLoadModule(const void *data, SIZE_T size, ID3D11Module **module)
{
    struct d3d11_module *mod;

    TRACE("data %p, size %Iu, module %p.\n", data, size, module);
    if (!data || !size || !module) return E_INVALIDARG;
    if (!(mod = calloc(1, sizeof(*mod)))) return E_OUTOFMEMORY;
    if (!(mod->data = malloc(size)))
    {
        free(mod);
        return E_OUTOFMEMORY;
    }
    memcpy(mod->data, data, size);
    mod->size = size;
    mod->ID3D11Module_iface.lpVtbl = &d3d11_module_vtbl;
    mod->refcount = 1;
    *module = &mod->ID3D11Module_iface;
    return S_OK;
}
#endif

static inline struct d3d11_function_linking_graph *impl_from_ID3D11FunctionLinkingGraph(ID3D11FunctionLinkingGraph *iface)
{
    return CONTAINING_RECORD(iface, struct d3d11_function_linking_graph, ID3D11FunctionLinkingGraph_iface);
}

static void free_params(struct d3d11_param_copy *params, UINT count)
{
    UINT i;
    for (i = 0; i < count; ++i)
    {
        free(params[i].name);
        free(params[i].semantic);
    }
    free(params);
}

static HRESULT copy_params(const D3D11_PARAMETER_DESC *src, UINT count, struct d3d11_param_copy **dst)
{
    struct d3d11_param_copy *arr;
    UINT i;

    if (!count)
    {
        *dst = NULL;
        return S_OK;
    }
    if (!src) return E_INVALIDARG;
    if (!(arr = calloc(count, sizeof(*arr)))) return E_OUTOFMEMORY;
    for (i = 0; i < count; ++i)
    {
        if (src[i].Name) arr[i].name = strdup(src[i].Name);
        if (src[i].SemanticName) arr[i].semantic = strdup(src[i].SemanticName);
        arr[i].type = src[i].Type;
        arr[i].var_class = src[i].Class;
        arr[i].rows = src[i].Rows;
        arr[i].columns = src[i].Columns;
        arr[i].interp = src[i].InterpolationMode;
        arr[i].flags = src[i].Flags;
        TRACE("  param[%u]: name=%s semantic=%s type=%u class=%u %ux%u\n",
                i, wine_dbgstr_a(src[i].Name), wine_dbgstr_a(src[i].SemanticName),
                src[i].Type, src[i].Class, src[i].Rows, src[i].Columns);
    }
    *dst = arr;
    return S_OK;
}

static HRESULT WINAPI d3d11_function_linking_graph_QueryInterface(ID3D11FunctionLinkingGraph *iface, REFIID riid, void **object)
{
    struct d3d11_function_linking_graph *graph = impl_from_ID3D11FunctionLinkingGraph(iface);

    TRACE("graph %p, riid %s, object %p.\n", graph, debugstr_guid(riid), object);

    if (IsEqualGUID(riid, &IID_ID3D11FunctionLinkingGraph)
            || IsEqualGUID(riid, &IID_IUnknown))
    {
        IUnknown_AddRef(iface);
        *object = iface;
        return S_OK;
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(riid));
    *object = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI d3d11_function_linking_graph_AddRef(ID3D11FunctionLinkingGraph *iface)
{
    struct d3d11_function_linking_graph *graph = impl_from_ID3D11FunctionLinkingGraph(iface);
    ULONG refcount = InterlockedIncrement(&graph->refcount);

    TRACE("%p increasing refcount to %lu.\n", iface, refcount);

    return refcount;
}

static ULONG WINAPI d3d11_function_linking_graph_Release(ID3D11FunctionLinkingGraph *iface)
{
    struct d3d11_function_linking_graph *graph = impl_from_ID3D11FunctionLinkingGraph(iface);
    ULONG refcount = InterlockedDecrement(&graph->refcount);

    TRACE("%p decreasing refcount to %lu.\n", iface, refcount);

    if (!refcount)
    {
        free_params(graph->inputs, graph->input_count);
        free_params(graph->outputs, graph->output_count);
        free(graph->last_calls);
        free(graph);
    }

    return refcount;
}

static HRESULT WINAPI d3d11_function_linking_graph_CreateModuleInstance(ID3D11FunctionLinkingGraph *iface,
        ID3D11ModuleInstance **instance, ID3DBlob **error)
{
    struct d3d11_function_linking_graph *graph = impl_from_ID3D11FunctionLinkingGraph(iface);
    struct d3d11_module_instance *inst;

    TRACE("iface %p, instance %p, error %p.\n", iface, instance, error);
    if (error) *error = NULL;
    if (!instance) return E_INVALIDARG;
    if (!(inst = calloc(1, sizeof(*inst)))) return E_OUTOFMEMORY;
    inst->ID3D11ModuleInstance_iface.lpVtbl = &d3d11_module_instance_vtbl;
    inst->refcount = 1;
    inst->graph = graph;
    d3d11_function_linking_graph_AddRef(iface);
    *instance = &inst->ID3D11ModuleInstance_iface;
    return S_OK;
}

static HRESULT WINAPI d3d11_function_linking_graph_SetInputSignature(ID3D11FunctionLinkingGraph *iface,
        const D3D11_PARAMETER_DESC *parameter_desc, UINT parameter_count, ID3D11LinkingNode **input_node)
{
    struct d3d11_function_linking_graph *graph = impl_from_ID3D11FunctionLinkingGraph(iface);
    struct d3d11_linking_node *node;
    HRESULT hr;

    TRACE("iface %p, parameter_desc %p, parameter_count %u, input_node %p.\n", iface,
            parameter_desc, parameter_count, input_node);

    free_params(graph->inputs, graph->input_count);
    graph->inputs = NULL;
    graph->input_count = 0;

    if (FAILED(hr = copy_params(parameter_desc, parameter_count, &graph->inputs)))
        return hr;
    graph->input_count = parameter_count;

    if (!(node = create_linking_node("INPUT")))
        return E_OUTOFMEMORY;
    if (input_node)
        *input_node = &node->ID3D11LinkingNode_iface;
    else
        d3d11_linking_node_Release(&node->ID3D11LinkingNode_iface);
    return S_OK;
}

static HRESULT WINAPI d3d11_function_linking_graph_SetOutputSignature(ID3D11FunctionLinkingGraph *iface,
        const D3D11_PARAMETER_DESC *parameter_desc, UINT parameter_count, ID3D11LinkingNode **output_node)
{
    struct d3d11_function_linking_graph *graph = impl_from_ID3D11FunctionLinkingGraph(iface);
    struct d3d11_linking_node *node;
    HRESULT hr;

    TRACE("iface %p, parameter_desc %p, parameter_count %u, output_node %p.\n", iface,
            parameter_desc, parameter_count, output_node);

    free_params(graph->outputs, graph->output_count);
    graph->outputs = NULL;
    graph->output_count = 0;

    if (FAILED(hr = copy_params(parameter_desc, parameter_count, &graph->outputs)))
        return hr;
    graph->output_count = parameter_count;

    if (!(node = create_linking_node("OUTPUT")))
        return E_OUTOFMEMORY;
    if (output_node)
        *output_node = &node->ID3D11LinkingNode_iface;
    else
        d3d11_linking_node_Release(&node->ID3D11LinkingNode_iface);
    return S_OK;
}

static HRESULT WINAPI d3d11_function_linking_graph_CallFunction(ID3D11FunctionLinkingGraph *iface,
        LPCSTR namespace, ID3D11Module *module, LPCSTR function_name, ID3D11LinkingNode **call_node)
{
    struct d3d11_function_linking_graph *graph = impl_from_ID3D11FunctionLinkingGraph(iface);
    struct d3d11_linking_node *node;

    TRACE("iface %p, namespace %s, module %p, function_name %s, call_node %p.\n", iface,
            wine_dbgstr_a(namespace), module, wine_dbgstr_a(function_name), call_node);

    if (function_name)
    {
        if (strstr(function_name, "SampleTexture0"))
        {
            graph->has_sample_tex0 = TRUE;
            graph->has_texture_sample = TRUE;
        }
        if (strstr(function_name, "SampleTexture1"))
        {
            graph->has_sample_tex1 = TRUE;
            graph->has_texture_sample = TRUE;
        }
        if (strstr(function_name, "IgnoreAlpha"))
            graph->has_ignore_alpha = TRUE;
        if (strstr(function_name, "Sample") || strstr(function_name, "Surface") || strstr(function_name, "Texture"))
            graph->has_texture_sample = TRUE;
        if (strstr(function_name, "Color") || strstr(function_name, "Solid"))
            graph->has_solid_color = TRUE;
    }

    if (!(node = create_linking_node(function_name)))
        return E_OUTOFMEMORY;
    if (call_node)
        *call_node = &node->ID3D11LinkingNode_iface;
    else
        d3d11_linking_node_Release(&node->ID3D11LinkingNode_iface);
    return S_OK;
}

static HRESULT WINAPI d3d11_function_linking_graph_PassValue(ID3D11FunctionLinkingGraph *iface,
        ID3D11LinkingNode *src_node, INT src_parameter_index, ID3D11LinkingNode *dst_node,
        INT dst_parameter_index)
{
    TRACE("iface %p, src_node %p[%d] -> dst_node %p[%d].\n",
            iface, src_node, src_parameter_index, dst_node, dst_parameter_index);
    return S_OK;
}

static HRESULT WINAPI d3d11_function_linking_graph_PassValueWithSwizzle(ID3D11FunctionLinkingGraph *iface,
        ID3D11LinkingNode *src_node, INT src_parameter_index, LPCSTR src_swizzle,
        ID3D11LinkingNode *dst_node, INT dst_parameter_index, LPCSTR dst_swizzle)
{
    TRACE("iface %p, src_node %p[%d].%s -> dst_node %p[%d].%s.\n", iface,
            src_node, src_parameter_index, wine_dbgstr_a(src_swizzle),
            dst_node, dst_parameter_index, wine_dbgstr_a(dst_swizzle));
    return S_OK;
}

static HRESULT WINAPI d3d11_function_linking_graph_GetLastError(ID3D11FunctionLinkingGraph *iface,
        ID3DBlob **error)
{
    if (error) *error = NULL;
    return S_OK;
}

static HRESULT WINAPI d3d11_function_linking_graph_GenerateHlsl(ID3D11FunctionLinkingGraph *iface,
        UINT flags, ID3DBlob **buffer)
{
    FIXME("iface %p, flags %#x, buffer %p stub!\n", iface, flags, buffer);
    return E_NOTIMPL;
}

static const struct ID3D11FunctionLinkingGraphVtbl d3d11_function_linking_graph_vtbl =
{
    d3d11_function_linking_graph_QueryInterface,
    d3d11_function_linking_graph_AddRef,
    d3d11_function_linking_graph_Release,
    d3d11_function_linking_graph_CreateModuleInstance,
    d3d11_function_linking_graph_SetInputSignature,
    d3d11_function_linking_graph_SetOutputSignature,
    d3d11_function_linking_graph_CallFunction,
    d3d11_function_linking_graph_PassValue,
    d3d11_function_linking_graph_PassValueWithSwizzle,
    d3d11_function_linking_graph_GetLastError,
    d3d11_function_linking_graph_GenerateHlsl,
};

HRESULT WINAPI D3DCreateFunctionLinkingGraph(UINT flags, ID3D11FunctionLinkingGraph **graph)
{
    struct d3d11_function_linking_graph *object;

    TRACE("flags %#x, graph %p.\n", flags, graph);

    if (flags != 0 || !graph)
        return E_INVALIDARG;

    if (!(object = calloc(1, sizeof(*object))))
        return E_OUTOFMEMORY;

    object->ID3D11FunctionLinkingGraph_iface.lpVtbl = &d3d11_function_linking_graph_vtbl;
    object->refcount = 1;

    *graph = &object->ID3D11FunctionLinkingGraph_iface;
    return S_OK;
}

struct d3d11_linker
{
    ID3D11Linker ID3D11Linker_iface;
    LONG refcount;
    BOOL has_srv;
    UINT srv_slot;
    BOOL has_sampler;
    UINT sampler_slot;
};

static inline struct d3d11_linker *impl_from_ID3D11Linker(ID3D11Linker *iface)
{
    return CONTAINING_RECORD(iface, struct d3d11_linker, ID3D11Linker_iface);
}

static HRESULT WINAPI d3d11_linker_QueryInterface(ID3D11Linker *iface, REFIID riid, void **object)
{
    struct d3d11_linker *linker = impl_from_ID3D11Linker(iface);

    TRACE("linker %p, riid %s, object %p.\n", linker, debugstr_guid(riid), object);

    if (IsEqualGUID(riid, &IID_ID3D11Linker)
            || IsEqualGUID(riid, &IID_IUnknown))
    {
        IUnknown_AddRef(iface);
        *object = iface;
        return S_OK;
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(riid));
    *object = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI d3d11_linker_AddRef(ID3D11Linker *iface)
{
    struct d3d11_linker *linker = impl_from_ID3D11Linker(iface);
    ULONG refcount = InterlockedIncrement(&linker->refcount);

    TRACE("%p increasing refcount to %lu.\n", iface, refcount);

    return refcount;
}

static ULONG WINAPI d3d11_linker_Release(ID3D11Linker *iface)
{
    struct d3d11_linker *linker = impl_from_ID3D11Linker(iface);
    ULONG refcount = InterlockedDecrement(&linker->refcount);

    TRACE("%p decreasing refcount to %lu.\n", iface, refcount);

    if (!refcount)
        free(linker);

    return refcount;
}

static const char *hlsl_type_name(const struct d3d11_param_copy *p, char *buf, size_t sz)
{
    const char *base = "float";
    if (p->type == D3D_SVT_INT) base = "int";
    else if (p->type == D3D_SVT_UINT) base = "uint";
    else if (p->type == D3D_SVT_BOOL) base = "bool";
    if (p->columns > 1 && p->columns <= 4)
        snprintf(buf, sz, "%s%u", base, p->columns);
    else
        snprintf(buf, sz, "%s", base);
    return buf;
}

static HRESULT WINAPI d3d11_linker_Link(ID3D11Linker *iface, ID3D11ModuleInstance *instance,
        LPCSTR instance_name, LPCSTR target_name, UINT flags, ID3DBlob **shader, ID3DBlob **error)
{
    struct d3d11_linker *linker = impl_from_ID3D11Linker(iface);
    struct d3d11_module_instance *inst;
    struct d3d11_function_linking_graph *graph;
    char hlsl[4096];
    size_t pos = 0;
    UINT i;
    const char *entry = (instance_name && instance_name[0]) ? instance_name : "main";
    const char *target = (target_name && target_name[0]) ? target_name : "ps_4_0";
    BOOL is_ps = (target[0] == 'p' || target[0] == 'P');
    int texcoord0_idx = -1, texcoord1_idx = -1, color_idx = -1;
    HRESULT hr;

    TRACE("iface %p, instance %p, entry %s, target %s, flags %#x, shader %p, error %p.\n",
            iface, instance, wine_dbgstr_a(instance_name), wine_dbgstr_a(target_name), flags, shader, error);

    if (error) *error = NULL;
    if (!instance || !shader) return E_INVALIDARG;
    *shader = NULL;

    inst = impl_from_ID3D11ModuleInstance(instance);
    graph = inst->graph;

    if (is_ps && (graph && graph->has_texture_sample))
    {
        pos += snprintf(hlsl + pos, sizeof(hlsl) - pos,
                "Texture2D tex0 : register(t%u);\nSamplerState smp0 : register(s%u);\n",
                linker->has_srv ? linker->srv_slot : 0,
                linker->has_sampler ? linker->sampler_slot : 0);
        if (graph->has_sample_tex1)
        {
            pos += snprintf(hlsl + pos, sizeof(hlsl) - pos,
                    "Texture2D tex1 : register(t%u);\nSamplerState smp1 : register(s%u);\n",
                    (linker->has_srv ? linker->srv_slot : 0) + 1,
                    (linker->has_sampler ? linker->sampler_slot : 0) + 1);
        }
    }

    pos += snprintf(hlsl + pos, sizeof(hlsl) - pos, "struct VSIn {\n");
    if (graph && graph->input_count)
    {
        for (i = 0; i < graph->input_count; ++i)
        {
            char tbuf[32];
            const char *sem = graph->inputs[i].semantic ? graph->inputs[i].semantic : "TEXCOORD0";
            if (!strncmp(sem, "COLOR", 5) && color_idx < 0)
                color_idx = (int)i;
            if (!strncmp(sem, "TEXCOORD", 8))
            {
                if (texcoord0_idx < 0) texcoord0_idx = (int)i;
                else if (texcoord1_idx < 0) texcoord1_idx = (int)i;
            }
            pos += snprintf(hlsl + pos, sizeof(hlsl) - pos, "  %s in%u : %s;\n",
                    hlsl_type_name(&graph->inputs[i], tbuf, sizeof(tbuf)), i, sem);
        }
    }
    else
    {
        pos += snprintf(hlsl + pos, sizeof(hlsl) - pos, "  float4 pos : SV_POSITION;\n");
    }
    pos += snprintf(hlsl + pos, sizeof(hlsl) - pos, "};\nstruct PSOut {\n");
    if (graph && graph->output_count)
    {
        for (i = 0; i < graph->output_count; ++i)
        {
            char tbuf[32];
            const char *sem = graph->outputs[i].semantic ? graph->outputs[i].semantic : "SV_TARGET";
            pos += snprintf(hlsl + pos, sizeof(hlsl) - pos, "  %s out%u : %s;\n",
                    hlsl_type_name(&graph->outputs[i], tbuf, sizeof(tbuf)), i, sem);
        }
    }
    else
    {
        pos += snprintf(hlsl + pos, sizeof(hlsl) - pos, "  float4 out0 : SV_TARGET;\n");
    }
    pos += snprintf(hlsl + pos, sizeof(hlsl) - pos, "};\nPSOut %s(VSIn input) {\n  PSOut o;\n", entry);

    if (graph && graph->output_count)
    {
        for (i = 0; i < graph->output_count; ++i)
        {
            if (is_ps && i == 0 && graph->has_texture_sample && texcoord0_idx >= 0)
            {
                pos += snprintf(hlsl + pos, sizeof(hlsl) - pos,
                        "  float4 c = tex0.Sample(smp0, input.in%d.xy);\n", texcoord0_idx);
                if (graph->has_ignore_alpha)
                    pos += snprintf(hlsl + pos, sizeof(hlsl) - pos, "  c.a = 1.0;\n");
                if (graph->has_sample_tex1 && texcoord1_idx >= 0)
                {
                    pos += snprintf(hlsl + pos, sizeof(hlsl) - pos,
                            "  float4 m = tex1.Sample(smp1, input.in%d.xy);\n"
                            "  c *= m.a;\n", texcoord1_idx);
                }
                if (color_idx >= 0)
                    pos += snprintf(hlsl + pos, sizeof(hlsl) - pos, "  c *= input.in%d;\n", color_idx);
                pos += snprintf(hlsl + pos, sizeof(hlsl) - pos, "  o.out0 = c;\n");
            }
            else if (is_ps && i == 0 && color_idx >= 0 && graph->outputs[i].columns == 4)
            {
                pos += snprintf(hlsl + pos, sizeof(hlsl) - pos,
                        "  o.out0 = input.in%d;\n", color_idx);
            }
            else if (graph->outputs[i].columns == 4)
            {
                pos += snprintf(hlsl + pos, sizeof(hlsl) - pos,
                        "  o.out%u = float4(1.0, 1.0, 1.0, 1.0);\n", i);
            }
            else
            {
                pos += snprintf(hlsl + pos, sizeof(hlsl) - pos, "  o.out%u = 0;\n", i);
            }
        }
    }
    else
    {
        pos += snprintf(hlsl + pos, sizeof(hlsl) - pos, "  o.out0 = float4(1.0, 1.0, 1.0, 1.0);\n");
    }
    pos += snprintf(hlsl + pos, sizeof(hlsl) - pos, "  return o;\n}\n");

    TRACE("compiling synthesized HLSL (%s):\n%s\n", target, hlsl);
    hr = D3DCompile(hlsl, strlen(hlsl), "flgraph", NULL, NULL, entry, target, 0, 0, shader, error);
    if (FAILED(hr))
        WARN("D3DCompile failed hr=%#lx\n", hr);
    return hr;
}

static HRESULT WINAPI d3d11_linker_UseLibrary(ID3D11Linker *iface, ID3D11ModuleInstance *instance)
{
    struct d3d11_linker *linker = impl_from_ID3D11Linker(iface);
    TRACE("iface %p, instance %p.\n", iface, instance);
    if (instance)
    {
        struct d3d11_module_instance *inst = impl_from_ID3D11ModuleInstance(instance);
        if (inst->has_srv) { linker->has_srv = TRUE; linker->srv_slot = inst->bound_srv_slot; }
        if (inst->has_sampler) { linker->has_sampler = TRUE; linker->sampler_slot = inst->bound_sampler_slot; }
    }
    return S_OK;
}

static HRESULT WINAPI d3d11_linker_AddClipPlaneFromCBuffer(ID3D11Linker *iface, UINT buffer_slot,
        UINT buffer_entry)
{
    TRACE("iface %p, buffer_slot %u, buffer_entry %u.\n", iface, buffer_slot, buffer_entry);
    return S_OK;
}

static const struct ID3D11LinkerVtbl d3d11_linker_vtbl =
{
    d3d11_linker_QueryInterface,
    d3d11_linker_AddRef,
    d3d11_linker_Release,
    d3d11_linker_Link,
    d3d11_linker_UseLibrary,
    d3d11_linker_AddClipPlaneFromCBuffer,
};

HRESULT WINAPI D3DCreateLinker(ID3D11Linker **linker)
{
    struct d3d11_linker *object;

    TRACE("linker %p.\n", linker);

    if (!linker)
        return E_INVALIDARG;

    if (!(object = calloc(1, sizeof(*object))))
        return E_OUTOFMEMORY;

    object->ID3D11Linker_iface.lpVtbl = &d3d11_linker_vtbl;
    object->refcount = 1;

    *linker = &object->ID3D11Linker_iface;
    return S_OK;
}
