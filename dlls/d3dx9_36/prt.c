/*
 * Copyright 2026 Kombucha Contributors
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

#include <math.h>
#include <stdio.h>
#include "d3dx9_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(d3dx);

static WCHAR *d3dx9_ansi_to_wide(const char *str)
{
    WCHAR *wide;
    int len;

    if (!str)
        return NULL;
    len = MultiByteToWideChar(CP_ACP, 0, str, -1, NULL, 0);
    if (len <= 0 || !(wide = malloc(len * sizeof(*wide))))
        return NULL;
    MultiByteToWideChar(CP_ACP, 0, str, -1, wide, len);
    return wide;
}

/* =========================================================================
 * Frame Hierarchy Helpers
 * ========================================================================= */

HRESULT WINAPI D3DXFrameAppendChild(D3DXFRAME *parent, const D3DXFRAME *child)
{
    D3DXFRAME *node;

    TRACE("parent %p, child %p.\n", parent, child);

    if (!parent || !child)
        return D3DERR_INVALIDCALL;

    if (!parent->pFrameFirstChild)
    {
        parent->pFrameFirstChild = (D3DXFRAME *)child;
        return D3D_OK;
    }

    node = parent->pFrameFirstChild;
    while (node->pFrameSibling)
        node = node->pFrameSibling;
    node->pFrameSibling = (D3DXFRAME *)child;
    return D3D_OK;
}

static UINT frame_count_named_matrices(const D3DXFRAME *frame)
{
    UINT count = 0;

    while (frame)
    {
        if (frame->Name)
            count++;
        if (frame->pFrameFirstChild)
            count += frame_count_named_matrices(frame->pFrameFirstChild);
        frame = frame->pFrameSibling;
    }
    return count;
}

UINT WINAPI D3DXFrameNumNamedMatrices(const D3DXFRAME *frame_root)
{
    TRACE("frame_root %p.\n", frame_root);
    return frame_count_named_matrices(frame_root);
}

static HRESULT frame_register_named_matrices(D3DXFRAME *frame, ID3DXAnimationController *controller)
{
    HRESULT hr;

    while (frame)
    {
        if (frame->Name)
        {
            hr = controller->lpVtbl->RegisterAnimationOutput(controller, frame->Name,
                    &frame->TransformationMatrix, NULL, NULL, NULL);
            if (FAILED(hr))
                return hr;
        }
        if (frame->pFrameFirstChild)
        {
            hr = frame_register_named_matrices(frame->pFrameFirstChild, controller);
            if (FAILED(hr))
                return hr;
        }
        frame = frame->pFrameSibling;
    }
    return D3D_OK;
}

HRESULT WINAPI D3DXFrameRegisterNamedMatrices(D3DXFRAME *frame_root,
        ID3DXAnimationController *animation_controller)
{
    TRACE("frame_root %p, animation_controller %p.\n", frame_root, animation_controller);

    if (!animation_controller)
        return D3DERR_INVALIDCALL;
    if (!frame_root)
        return D3D_OK;

    return frame_register_named_matrices(frame_root, animation_controller);
}

static HRESULT frame_calc_bounds(const D3DXFRAME *frame, const D3DXMATRIX *parent_mat,
        D3DXVECTOR3 *min_pt, D3DXVECTOR3 *max_pt, BOOL *has_verts)
{
    D3DXMATRIX combined;
    const D3DXMESHCONTAINER *mc;
    HRESULT hr;

    while (frame)
    {
        D3DXMatrixMultiply(&combined, &frame->TransformationMatrix, parent_mat);
        mc = frame->pMeshContainer;
        while (mc)
        {
            if (mc->MeshData.Type == D3DXMESHTYPE_MESH && mc->MeshData.pMesh)
            {
                ID3DXMesh *mesh = mc->MeshData.pMesh;
                DWORD num_verts = mesh->lpVtbl->GetNumVertices(mesh);
                DWORD stride = mesh->lpVtbl->GetNumBytesPerVertex(mesh);
                void *vb = NULL;

                if (num_verts && stride >= sizeof(D3DXVECTOR3)
                        && SUCCEEDED(mesh->lpVtbl->LockVertexBuffer(mesh, D3DLOCK_READONLY, &vb)))
                {
                    DWORD i;
                    for (i = 0; i < num_verts; ++i)
                    {
                        const D3DXVECTOR3 *p = (const D3DXVECTOR3 *)((const BYTE *)vb + i * stride);
                        D3DXVECTOR3 tp;

                        D3DXVec3TransformCoord(&tp, p, &combined);
                        if (!*has_verts)
                        {
                            *min_pt = tp;
                            *max_pt = tp;
                            *has_verts = TRUE;
                        }
                        else
                        {
                            if (tp.x < min_pt->x) min_pt->x = tp.x;
                            if (tp.y < min_pt->y) min_pt->y = tp.y;
                            if (tp.z < min_pt->z) min_pt->z = tp.z;
                            if (tp.x > max_pt->x) max_pt->x = tp.x;
                            if (tp.y > max_pt->y) max_pt->y = tp.y;
                            if (tp.z > max_pt->z) max_pt->z = tp.z;
                        }
                    }
                    mesh->lpVtbl->UnlockVertexBuffer(mesh);
                }
            }
            mc = mc->pNextMeshContainer;
        }
        if (frame->pFrameFirstChild)
        {
            hr = frame_calc_bounds(frame->pFrameFirstChild, &combined, min_pt, max_pt, has_verts);
            if (FAILED(hr))
                return hr;
        }
        frame = frame->pFrameSibling;
    }
    return D3D_OK;
}

HRESULT WINAPI D3DXFrameCalculateBoundingSphere(const D3DXFRAME *frame_root,
        D3DXVECTOR3 *center, FLOAT *radius)
{
    D3DXMATRIX identity;
    D3DXVECTOR3 min_pt = {0.0f, 0.0f, 0.0f}, max_pt = {0.0f, 0.0f, 0.0f}, diff;
    BOOL has_verts = FALSE;
    HRESULT hr;

    TRACE("frame_root %p, center %p, radius %p.\n", frame_root, center, radius);

    if (!center || !radius)
        return D3DERR_INVALIDCALL;

    center->x = center->y = center->z = 0.0f;
    *radius = 0.0f;
    if (!frame_root)
        return D3D_OK;

    D3DXMatrixIdentity(&identity);
    hr = frame_calc_bounds(frame_root, &identity, &min_pt, &max_pt, &has_verts);
    if (FAILED(hr))
        return hr;

    if (has_verts)
    {
        center->x = 0.5f * (min_pt.x + max_pt.x);
        center->y = 0.5f * (min_pt.y + max_pt.y);
        center->z = 0.5f * (min_pt.z + max_pt.z);
        diff.x = max_pt.x - center->x;
        diff.y = max_pt.y - center->y;
        diff.z = max_pt.z - center->z;
        *radius = D3DXVec3Length(&diff);
    }
    return D3D_OK;
}

static BOOL write_all(HANDLE hfile, const void *buf, DWORD size)
{
    DWORD written = 0;
    return WriteFile(hfile, buf, size, &written, NULL) && written == size;
}

static BOOL write_text(HANDLE hfile, const char *s)
{
    return write_all(hfile, s, (DWORD)strlen(s));
}

static BOOL write_x_mesh_text(HANDLE hfile, ID3DXMesh *mesh)
{
    DWORD num_verts, num_faces, stride, i;
    BOOL indices_32bit;
    void *vb = NULL, *ib = NULL;
    char line[256];
    BOOL ok = FALSE;

    num_verts = mesh->lpVtbl->GetNumVertices(mesh);
    num_faces = mesh->lpVtbl->GetNumFaces(mesh);
    stride = mesh->lpVtbl->GetNumBytesPerVertex(mesh);
    indices_32bit = (mesh->lpVtbl->GetOptions(mesh) & D3DXMESH_32BIT) != 0;

    if (FAILED(mesh->lpVtbl->LockVertexBuffer(mesh, D3DLOCK_READONLY, &vb)))
        return FALSE;
    if (FAILED(mesh->lpVtbl->LockIndexBuffer(mesh, D3DLOCK_READONLY, &ib)))
    {
        mesh->lpVtbl->UnlockVertexBuffer(mesh);
        return FALSE;
    }

    sprintf(line, "Mesh {\n %lu;\n", (unsigned long)num_verts);
    if (!write_text(hfile, line))
        goto done;

    for (i = 0; i < num_verts; ++i)
    {
        const D3DXVECTOR3 *p = (const D3DXVECTOR3 *)((const BYTE *)vb + i * stride);
        sprintf(line, " %.6f;%.6f;%.6f;%c\n", p->x, p->y, p->z, (i + 1 < num_verts) ? ',' : ';');
        if (!write_text(hfile, line))
            goto done;
    }

    sprintf(line, " %lu;\n", (unsigned long)num_faces);
    if (!write_text(hfile, line))
        goto done;

    for (i = 0; i < num_faces; ++i)
    {
        DWORD i0, i1, i2;
        if (indices_32bit)
        {
            const DWORD *idx = (const DWORD *)ib + i * 3;
            i0 = idx[0]; i1 = idx[1]; i2 = idx[2];
        }
        else
        {
            const WORD *idx = (const WORD *)ib + i * 3;
            i0 = idx[0]; i1 = idx[1]; i2 = idx[2];
        }
        sprintf(line, " 3;%lu,%lu,%lu;%c\n", (unsigned long)i0, (unsigned long)i1, (unsigned long)i2,
                (i + 1 < num_faces) ? ',' : ';');
        if (!write_text(hfile, line))
            goto done;
    }

    ok = write_text(hfile, "}\n");

done:
    mesh->lpVtbl->UnlockIndexBuffer(mesh);
    mesh->lpVtbl->UnlockVertexBuffer(mesh);
    return ok;
}

static BOOL write_x_frame_text(HANDLE hfile, const D3DXFRAME *frame)
{
    char line[512];
    const D3DXMESHCONTAINER *mc;
    const float *m;

    while (frame)
    {
        if (frame->Name && frame->Name[0])
            sprintf(line, "Frame %s {\n", frame->Name);
        else
            strcpy(line, "Frame {\n");
        if (!write_text(hfile, line))
            return FALSE;

        m = &frame->TransformationMatrix._11;
        sprintf(line,
                " FrameTransformMatrix {\n"
                "  %.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,"
                "%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f;;\n"
                " }\n",
                m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7],
                m[8], m[9], m[10], m[11], m[12], m[13], m[14], m[15]);
        if (!write_text(hfile, line))
            return FALSE;

        mc = frame->pMeshContainer;
        while (mc)
        {
            if (mc->MeshData.Type == D3DXMESHTYPE_MESH && mc->MeshData.pMesh)
            {
                if (!write_x_mesh_text(hfile, mc->MeshData.pMesh))
                    return FALSE;
            }
            mc = mc->pNextMeshContainer;
        }

        if (frame->pFrameFirstChild && !write_x_frame_text(hfile, frame->pFrameFirstChild))
            return FALSE;

        if (!write_text(hfile, "}\n"))
            return FALSE;

        frame = frame->pFrameSibling;
    }
    return TRUE;
}

HRESULT WINAPI D3DXSaveMeshToXW(const WCHAR *filename, ID3DXMesh *mesh, const DWORD *adjacency,
        const D3DXMATERIAL *materials, const D3DXEFFECTINSTANCE *effect_instances,
        DWORD material_count, DWORD format)
{
    HANDLE hfile;
    BOOL ok;

    TRACE("filename %s, mesh %p, adjacency %p, materials %p, effect_instances %p, "
            "material_count %lu, format %#lx.\n",
            debugstr_w(filename), mesh, adjacency, materials, effect_instances,
            material_count, format);

    if (!filename || !mesh)
        return D3DERR_INVALIDCALL;

    hfile = CreateFileW(filename, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hfile == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());

    ok = write_text(hfile, "xof 0303txt 0032\n") && write_x_mesh_text(hfile, mesh);
    CloseHandle(hfile);
    return ok ? D3D_OK : E_FAIL;
}

HRESULT WINAPI D3DXSaveMeshToXA(const char *filename, ID3DXMesh *mesh, const DWORD *adjacency,
        const D3DXMATERIAL *materials, const D3DXEFFECTINSTANCE *effect_instances,
        DWORD material_count, DWORD format)
{
    WCHAR *filename_w;
    HRESULT hr;

    TRACE("filename %s, mesh %p.\n", debugstr_a(filename), mesh);

    if (!filename || !mesh)
        return D3DERR_INVALIDCALL;

    if (!(filename_w = d3dx9_ansi_to_wide(filename)))
        return E_OUTOFMEMORY;

    hr = D3DXSaveMeshToXW(filename_w, mesh, adjacency, materials, effect_instances,
            material_count, format);
    free(filename_w);
    return hr;
}

HRESULT WINAPI D3DXSaveMeshHierarchyToFileW(const WCHAR *filename, DWORD format,
        const D3DXFRAME *frame_root, ID3DXAnimationController *animation_controller,
        ID3DXSaveUserData *user_data_saver)
{
    HANDLE hfile;
    BOOL ok;

    TRACE("filename %s, format %#lx, frame_root %p, animation_controller %p, user_data_saver %p.\n",
            debugstr_w(filename), format, frame_root, animation_controller, user_data_saver);

    if (!filename || !frame_root)
        return D3DERR_INVALIDCALL;

    hfile = CreateFileW(filename, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hfile == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());

    ok = write_text(hfile, "xof 0303txt 0032\n") && write_x_frame_text(hfile, frame_root);
    CloseHandle(hfile);
    return ok ? D3D_OK : E_FAIL;
}

HRESULT WINAPI D3DXSaveMeshHierarchyToFileA(const char *filename, DWORD format,
        const D3DXFRAME *frame_root, ID3DXAnimationController *animation_controller,
        ID3DXSaveUserData *user_data_saver)
{
    WCHAR *filename_w;
    HRESULT hr;

    TRACE("filename %s, format %#lx, frame_root %p.\n", debugstr_a(filename), format, frame_root);

    if (!filename || !frame_root)
        return D3DERR_INVALIDCALL;

    if (!(filename_w = d3dx9_ansi_to_wide(filename)))
        return E_OUTOFMEMORY;

    hr = D3DXSaveMeshHierarchyToFileW(filename_w, format, frame_root, animation_controller, user_data_saver);
    free(filename_w);
    return hr;
}

/* =========================================================================
 * Mesh / Tangent / OutputDecl / XOF / Strips / Split / Concat / Simplify
 * ========================================================================= */

HRESULT WINAPI D3DXLoadMeshFromXof(struct ID3DXFileData *file_data, DWORD flags,
        struct IDirect3DDevice9 *device, struct ID3DXBuffer **adjacency,
        struct ID3DXBuffer **materials, struct ID3DXBuffer **effect_instances,
        DWORD *material_count, struct ID3DXMesh **mesh)
{
    TRACE("file_data %p, flags %#lx, device %p, mesh %p.\n", file_data, flags, device, mesh);

    if (!file_data || !device || !mesh)
        return D3DERR_INVALIDCALL;

    return D3DXLoadSkinMeshFromXof(file_data, flags, device, adjacency, materials,
            effect_instances, material_count, NULL, mesh);
}

HRESULT WINAPI D3DXComputeTangent(ID3DXMesh *mesh, DWORD stage, DWORD tangent_idx,
        DWORD binorm_idx, DWORD wrap, const DWORD *adjacency)
{
    DWORD options = D3DXTANGENT_GENERATE_IN_PLACE | D3DXTANGENT_ORTHOGONALIZE_FROM_U;
    DWORD u_sem = (tangent_idx == D3DX_DEFAULT) ? D3DX_DEFAULT : D3DDECLUSAGE_TANGENT;
    DWORD v_sem = (binorm_idx == D3DX_DEFAULT) ? D3DX_DEFAULT : D3DDECLUSAGE_BINORMAL;

    TRACE("mesh %p, stage %lu, tangent_idx %lu, binorm_idx %lu, wrap %lu, adjacency %p.\n",
            mesh, stage, tangent_idx, binorm_idx, wrap, adjacency);

    if (!mesh)
        return D3DERR_INVALIDCALL;

    if (wrap)
        options |= D3DXTANGENT_WRAP_UV;

    return D3DXComputeTangentFrameEx(mesh, D3DDECLUSAGE_TEXCOORD, stage,
            u_sem, tangent_idx == D3DX_DEFAULT ? 0 : tangent_idx,
            v_sem, binorm_idx == D3DX_DEFAULT ? 0 : binorm_idx,
            D3DX_DEFAULT, 0, options, adjacency, -1.01f, -0.01f, -1.01f, NULL, NULL);
}

HRESULT WINAPI D3DXComputeTangentFrame(ID3DXMesh *mesh, DWORD options)
{
    TRACE("mesh %p, options %#lx.\n", mesh, options);

    if (!mesh)
        return D3DERR_INVALIDCALL;

    return D3DXComputeTangentFrameEx(mesh, D3DDECLUSAGE_TEXCOORD, 0,
            D3DDECLUSAGE_TANGENT, 0, D3DDECLUSAGE_BINORMAL, 0,
            D3DDECLUSAGE_NORMAL, 0, options | D3DXTANGENT_GENERATE_IN_PLACE,
            NULL, -1.01f, -0.01f, -1.01f, NULL, NULL);
}

static WORD decl_type_size(BYTE type)
{
    switch (type)
    {
        case D3DDECLTYPE_FLOAT1:    return 4;
        case D3DDECLTYPE_FLOAT2:    return 8;
        case D3DDECLTYPE_FLOAT3:    return 12;
        case D3DDECLTYPE_FLOAT4:    return 16;
        case D3DDECLTYPE_D3DCOLOR:  return 4;
        case D3DDECLTYPE_UBYTE4:    return 4;
        case D3DDECLTYPE_SHORT2:    return 4;
        case D3DDECLTYPE_SHORT4:    return 8;
        case D3DDECLTYPE_UBYTE4N:   return 4;
        case D3DDECLTYPE_SHORT2N:   return 4;
        case D3DDECLTYPE_SHORT4N:   return 8;
        case D3DDECLTYPE_USHORT2N:  return 4;
        case D3DDECLTYPE_USHORT4N:  return 8;
        case D3DDECLTYPE_UDEC3:     return 4;
        case D3DDECLTYPE_DEC3N:     return 4;
        case D3DDECLTYPE_FLOAT16_2: return 4;
        case D3DDECLTYPE_FLOAT16_4: return 8;
        default:                    return 0;
    }
}

HRESULT WINAPI D3DXGenerateOutputDecl(D3DVERTEXELEMENT9 *decl_out, const D3DVERTEXELEMENT9 *decl_in)
{
    UINT i = 0, out_idx = 0;
    WORD offset = 0;
    static const D3DVERTEXELEMENT9 end_elem = D3DDECL_END();

    TRACE("decl_out %p, decl_in %p.\n", decl_out, decl_in);

    if (!decl_out || !decl_in)
        return D3DERR_INVALIDCALL;

    while (i < MAX_FVF_DECL_SIZE - 1 && decl_in[i].Stream != 0xff)
    {
        D3DVERTEXELEMENT9 el = decl_in[i++];
        if (el.Method == D3DDECLMETHOD_CROSSUV || el.Method == D3DDECLMETHOD_UV)
        {
            el.Type = D3DDECLTYPE_FLOAT3;
            el.Method = D3DDECLMETHOD_DEFAULT;
        }
        else if (el.Method == D3DDECLMETHOD_PARTIALU || el.Method == D3DDECLMETHOD_PARTIALV)
        {
            el.Type = D3DDECLTYPE_FLOAT3;
            el.Method = D3DDECLMETHOD_DEFAULT;
        }
        else if (el.Method == D3DDECLMETHOD_LOOKUP || el.Method == D3DDECLMETHOD_LOOKUPPRESAMPLED)
        {
            el.Type = D3DDECLTYPE_FLOAT4;
            el.Method = D3DDECLMETHOD_DEFAULT;
        }
        el.Stream = 0;
        el.Offset = offset;
        offset += decl_type_size(el.Type);
        decl_out[out_idx++] = el;
    }

    decl_out[out_idx] = end_elem;
    return D3D_OK;
}

HRESULT WINAPI D3DXConvertMeshSubsetToStrips(struct ID3DXBaseMesh *mesh_in, DWORD attribute_id,
        DWORD ib_flags, struct IDirect3DIndexBuffer9 **index_buffer, DWORD *index_count,
        struct ID3DXBuffer **strip_lengths, DWORD *strip_count)
{
    IDirect3DDevice9 *device = NULL;
    IDirect3DIndexBuffer9 *ib_out = NULL;
    D3DXATTRIBUTERANGE *table = NULL;
    DWORD table_size = 0, face_start = 0, face_count = 0, num_faces, i;
    BOOL in_32bit, out_32bit;
    void *in_ib = NULL, *out_ib = NULL;
    HRESULT hr;

    TRACE("mesh_in %p, attribute_id %lu, ib_flags %#lx, index_buffer %p, index_count %p, "
            "strip_lengths %p, strip_count %p.\n",
            mesh_in, attribute_id, ib_flags, index_buffer, index_count, strip_lengths, strip_count);

    if (!mesh_in || !index_buffer || !index_count)
        return D3DERR_INVALIDCALL;

    *index_buffer = NULL;
    *index_count = 0;
    if (strip_lengths)
        *strip_lengths = NULL;
    if (strip_count)
        *strip_count = 0;

    num_faces = mesh_in->lpVtbl->GetNumFaces(mesh_in);
    mesh_in->lpVtbl->GetAttributeTable(mesh_in, NULL, &table_size);
    if (table_size)
    {
        if (!(table = malloc(table_size * sizeof(*table))))
            return E_OUTOFMEMORY;
        mesh_in->lpVtbl->GetAttributeTable(mesh_in, table, &table_size);
        for (i = 0; i < table_size; ++i)
        {
            if (table[i].AttribId == attribute_id)
            {
                face_start = table[i].FaceStart;
                face_count = table[i].FaceCount;
                break;
            }
        }
        free(table);
    }
    else if (attribute_id == 0)
    {
        face_start = 0;
        face_count = num_faces;
    }

    if (!face_count)
        return D3D_OK;

    if (FAILED(hr = mesh_in->lpVtbl->GetDevice(mesh_in, &device)))
        return hr;

    in_32bit = (mesh_in->lpVtbl->GetOptions(mesh_in) & D3DXMESH_32BIT) != 0;
    out_32bit = (ib_flags & D3DXMESH_32BIT) != 0;

    hr = IDirect3DDevice9_CreateIndexBuffer(device, face_count * 3 * (out_32bit ? 4 : 2),
            0, out_32bit ? D3DFMT_INDEX32 : D3DFMT_INDEX16, D3DPOOL_MANAGED, &ib_out, NULL);
    IDirect3DDevice9_Release(device);
    if (FAILED(hr))
        return hr;

    if (FAILED(hr = mesh_in->lpVtbl->LockIndexBuffer(mesh_in, D3DLOCK_READONLY, &in_ib)))
    {
        IDirect3DIndexBuffer9_Release(ib_out);
        return hr;
    }
    if (FAILED(hr = IDirect3DIndexBuffer9_Lock(ib_out, 0, 0, &out_ib, 0)))
    {
        mesh_in->lpVtbl->UnlockIndexBuffer(mesh_in);
        IDirect3DIndexBuffer9_Release(ib_out);
        return hr;
    }

    for (i = 0; i < face_count * 3; ++i)
    {
        DWORD idx = in_32bit ? ((const DWORD *)in_ib)[face_start * 3 + i]
                             : ((const WORD *)in_ib)[face_start * 3 + i];
        if (out_32bit)
            ((DWORD *)out_ib)[i] = idx;
        else
            ((WORD *)out_ib)[i] = (WORD)idx;
    }

    IDirect3DIndexBuffer9_Unlock(ib_out);
    mesh_in->lpVtbl->UnlockIndexBuffer(mesh_in);

    if (strip_lengths)
    {
        ID3DXBuffer *buf = NULL;
        DWORD *lens;
        if (FAILED(hr = D3DXCreateBuffer(face_count * sizeof(DWORD), &buf)))
        {
            IDirect3DIndexBuffer9_Release(ib_out);
            return hr;
        }
        lens = ID3DXBuffer_GetBufferPointer(buf);
        for (i = 0; i < face_count; ++i)
            lens[i] = 3;
        *strip_lengths = buf;
    }

    *index_buffer = ib_out;
    *index_count = face_count * 3;
    if (strip_count)
        *strip_count = face_count;
    return D3D_OK;
}

HRESULT WINAPI D3DXConcatenateMeshes(struct ID3DXMesh **meshes, UINT mesh_count, DWORD flags,
        const D3DXMATRIX *geometry_matrices, const D3DXMATRIX *texture_matrices,
        const D3DVERTEXELEMENT9 *declaration, struct IDirect3DDevice9 *device,
        struct ID3DXMesh **mesh_out)
{
    D3DVERTEXELEMENT9 target_decl[MAX_FVF_DECL_SIZE];
    ID3DXMesh *out = NULL;
    DWORD total_faces = 0, total_verts = 0, out_stride;
    DWORD vert_offset = 0, face_offset = 0;
    BOOL out_32bit;
    BYTE *out_vb = NULL;
    void *out_ib = NULL;
    DWORD *out_ab = NULL;
    UINT m;
    HRESULT hr;

    TRACE("meshes %p, mesh_count %u, flags %#lx, geometry_matrices %p, texture_matrices %p, "
            "declaration %p, device %p, mesh_out %p.\n",
            meshes, mesh_count, flags, geometry_matrices, texture_matrices,
            declaration, device, mesh_out);

    if (!meshes || !mesh_count || !device || !mesh_out)
        return D3DERR_INVALIDCALL;

    *mesh_out = NULL;

    for (m = 0; m < mesh_count; ++m)
    {
        if (!meshes[m])
            return D3DERR_INVALIDCALL;
        total_faces += meshes[m]->lpVtbl->GetNumFaces(meshes[m]);
        total_verts += meshes[m]->lpVtbl->GetNumVertices(meshes[m]);
    }

    if (declaration)
        memcpy(target_decl, declaration, D3DXGetDeclLength(declaration) * sizeof(*declaration) + sizeof(*declaration));
    else if (FAILED(hr = meshes[0]->lpVtbl->GetDeclaration(meshes[0], target_decl)))
        return hr;

    if (total_verts > 0xffff)
        flags |= D3DXMESH_32BIT;
    out_32bit = (flags & D3DXMESH_32BIT) != 0;

    if (FAILED(hr = D3DXCreateMesh(total_faces, total_verts, flags, target_decl, device, &out)))
        return hr;

    out_stride = out->lpVtbl->GetNumBytesPerVertex(out);

    if (FAILED(hr = out->lpVtbl->LockVertexBuffer(out, 0, (void **)&out_vb)))
        goto fail;
    if (FAILED(hr = out->lpVtbl->LockIndexBuffer(out, 0, &out_ib)))
    {
        out->lpVtbl->UnlockVertexBuffer(out);
        goto fail;
    }
    if (FAILED(hr = out->lpVtbl->LockAttributeBuffer(out, 0, &out_ab)))
    {
        out->lpVtbl->UnlockIndexBuffer(out);
        out->lpVtbl->UnlockVertexBuffer(out);
        goto fail;
    }

    for (m = 0; m < mesh_count; ++m)
    {
        ID3DXMesh *cloned = NULL;
        DWORD nv, nf, i;
        BOOL src_32bit;
        BYTE *src_vb = NULL;
        void *src_ib = NULL;
        DWORD *src_ab = NULL;

        hr = meshes[m]->lpVtbl->CloneMesh(meshes[m], flags, target_decl, device, &cloned);
        if (FAILED(hr))
            break;

        nv = cloned->lpVtbl->GetNumVertices(cloned);
        nf = cloned->lpVtbl->GetNumFaces(cloned);
        src_32bit = (cloned->lpVtbl->GetOptions(cloned) & D3DXMESH_32BIT) != 0;

        if (SUCCEEDED(cloned->lpVtbl->LockVertexBuffer(cloned, D3DLOCK_READONLY, (void **)&src_vb)))
        {
            memcpy(out_vb + vert_offset * out_stride, src_vb, nv * out_stride);
            if (geometry_matrices)
            {
                const D3DVERTEXELEMENT9 *el;
                for (el = target_decl; el->Stream != 0xff; ++el)
                {
                    if (el->Usage == D3DDECLUSAGE_POSITION && el->Type == D3DDECLTYPE_FLOAT3)
                    {
                        for (i = 0; i < nv; ++i)
                        {
                            D3DXVECTOR3 *p = (D3DXVECTOR3 *)(out_vb + (vert_offset + i) * out_stride + el->Offset);
                            D3DXVec3TransformCoord(p, p, &geometry_matrices[m]);
                        }
                    }
                    else if (el->Usage == D3DDECLUSAGE_NORMAL && el->Type == D3DDECLTYPE_FLOAT3)
                    {
                        for (i = 0; i < nv; ++i)
                        {
                            D3DXVECTOR3 *n = (D3DXVECTOR3 *)(out_vb + (vert_offset + i) * out_stride + el->Offset);
                            D3DXVec3TransformNormal(n, n, &geometry_matrices[m]);
                            D3DXVec3Normalize(n, n);
                        }
                    }
                }
            }
            if (texture_matrices)
            {
                const D3DVERTEXELEMENT9 *el;
                for (el = target_decl; el->Stream != 0xff; ++el)
                {
                    if (el->Usage == D3DDECLUSAGE_TEXCOORD && el->Type == D3DDECLTYPE_FLOAT2)
                    {
                        for (i = 0; i < nv; ++i)
                        {
                            D3DXVECTOR2 *uv = (D3DXVECTOR2 *)(out_vb + (vert_offset + i) * out_stride + el->Offset);
                            D3DXVECTOR3 tmp = { uv->x, uv->y, 0.0f };
                            D3DXVec3TransformCoord(&tmp, &tmp, &texture_matrices[m]);
                            uv->x = tmp.x;
                            uv->y = tmp.y;
                        }
                    }
                }
            }
            cloned->lpVtbl->UnlockVertexBuffer(cloned);
        }

        if (SUCCEEDED(cloned->lpVtbl->LockIndexBuffer(cloned, D3DLOCK_READONLY, &src_ib)))
        {
            for (i = 0; i < nf * 3; ++i)
            {
                DWORD idx = (src_32bit ? ((const DWORD *)src_ib)[i] : ((const WORD *)src_ib)[i]) + vert_offset;
                if (out_32bit)
                    ((DWORD *)out_ib)[face_offset * 3 + i] = idx;
                else
                    ((WORD *)out_ib)[face_offset * 3 + i] = (WORD)idx;
            }
            cloned->lpVtbl->UnlockIndexBuffer(cloned);
        }

        if (SUCCEEDED(cloned->lpVtbl->LockAttributeBuffer(cloned, D3DLOCK_READONLY, &src_ab)))
        {
            memcpy(out_ab + face_offset, src_ab, nf * sizeof(DWORD));
            cloned->lpVtbl->UnlockAttributeBuffer(cloned);
        }

        cloned->lpVtbl->Release(cloned);
        vert_offset += nv;
        face_offset += nf;
    }

    out->lpVtbl->UnlockAttributeBuffer(out);
    out->lpVtbl->UnlockIndexBuffer(out);
    out->lpVtbl->UnlockVertexBuffer(out);

    if (FAILED(hr))
        goto fail;

    *mesh_out = out;
    return D3D_OK;

fail:
    if (out)
        out->lpVtbl->Release(out);
    return hr;
}

HRESULT WINAPI D3DXSplitMesh(ID3DXMesh *mesh_in, const DWORD *adjacency_in, const DWORD max_size,
        const DWORD flags, DWORD *mesh_out_count, ID3DXBuffer **mesh_out,
        ID3DXBuffer **adjacency_out, ID3DXBuffer **face_remap_out, ID3DXBuffer **vertex_remap_out)
{
    D3DVERTEXELEMENT9 decl[MAX_FVF_DECL_SIZE];
    IDirect3DDevice9 *device = NULL;
    ID3DXMesh *cloned = NULL;
    ID3DXBuffer *meshes_buf = NULL, *adj_buf = NULL, *fremap_buf = NULL, *vremap_buf = NULL;
    DWORD num_faces, num_verts, i;
    HRESULT hr;

    TRACE("mesh_in %p, adjacency_in %p, max_size %lu, flags %#lx, mesh_out_count %p, mesh_out %p.\n",
            mesh_in, adjacency_in, max_size, flags, mesh_out_count, mesh_out);

    if (!mesh_in || !max_size || !mesh_out_count || !mesh_out)
        return D3DERR_INVALIDCALL;

    *mesh_out_count = 0;
    *mesh_out = NULL;
    if (adjacency_out) *adjacency_out = NULL;
    if (face_remap_out) *face_remap_out = NULL;
    if (vertex_remap_out) *vertex_remap_out = NULL;

    num_faces = mesh_in->lpVtbl->GetNumFaces(mesh_in);
    num_verts = mesh_in->lpVtbl->GetNumVertices(mesh_in);

    if (FAILED(hr = mesh_in->lpVtbl->GetDevice(mesh_in, &device)))
        return hr;
    if (FAILED(hr = mesh_in->lpVtbl->GetDeclaration(mesh_in, decl)))
    {
        IDirect3DDevice9_Release(device);
        return hr;
    }

    hr = mesh_in->lpVtbl->CloneMesh(mesh_in, flags, decl, device, &cloned);
    IDirect3DDevice9_Release(device);
    if (FAILED(hr))
        return hr;

    if (FAILED(hr = D3DXCreateBuffer(sizeof(ID3DXMesh *), &meshes_buf)))
        goto fail;
    *(ID3DXMesh **)ID3DXBuffer_GetBufferPointer(meshes_buf) = cloned;

    if (adjacency_out)
    {
        ID3DXBuffer *sub_adj = NULL;
        if (FAILED(hr = D3DXCreateBuffer(sizeof(ID3DXBuffer *), &adj_buf)))
            goto fail;
        if (FAILED(hr = D3DXCreateBuffer(num_faces * 3 * sizeof(DWORD), &sub_adj)))
            goto fail;
        if (adjacency_in)
            memcpy(ID3DXBuffer_GetBufferPointer(sub_adj), adjacency_in, num_faces * 3 * sizeof(DWORD));
        else
            memset(ID3DXBuffer_GetBufferPointer(sub_adj), 0xff, num_faces * 3 * sizeof(DWORD));
        *(ID3DXBuffer **)ID3DXBuffer_GetBufferPointer(adj_buf) = sub_adj;
    }

    if (face_remap_out)
    {
        ID3DXBuffer *sub_fr = NULL;
        DWORD *fr;
        if (FAILED(hr = D3DXCreateBuffer(sizeof(ID3DXBuffer *), &fremap_buf)))
            goto fail;
        if (FAILED(hr = D3DXCreateBuffer(num_faces * sizeof(DWORD), &sub_fr)))
            goto fail;
        fr = ID3DXBuffer_GetBufferPointer(sub_fr);
        for (i = 0; i < num_faces; ++i)
            fr[i] = i;
        *(ID3DXBuffer **)ID3DXBuffer_GetBufferPointer(fremap_buf) = sub_fr;
    }

    if (vertex_remap_out)
    {
        ID3DXBuffer *sub_vr = NULL;
        DWORD *vr;
        if (FAILED(hr = D3DXCreateBuffer(sizeof(ID3DXBuffer *), &vremap_buf)))
            goto fail;
        if (FAILED(hr = D3DXCreateBuffer(num_verts * sizeof(DWORD), &sub_vr)))
            goto fail;
        vr = ID3DXBuffer_GetBufferPointer(sub_vr);
        for (i = 0; i < num_verts; ++i)
            vr[i] = i;
        *(ID3DXBuffer **)ID3DXBuffer_GetBufferPointer(vremap_buf) = sub_vr;
    }

    *mesh_out_count = 1;
    *mesh_out = meshes_buf;
    if (adjacency_out) *adjacency_out = adj_buf;
    if (face_remap_out) *face_remap_out = fremap_buf;
    if (vertex_remap_out) *vertex_remap_out = vremap_buf;
    return D3D_OK;

fail:
    if (vremap_buf) ID3DXBuffer_Release(vremap_buf);
    if (fremap_buf) ID3DXBuffer_Release(fremap_buf);
    if (adj_buf) ID3DXBuffer_Release(adj_buf);
    if (meshes_buf) ID3DXBuffer_Release(meshes_buf);
    if (cloned) cloned->lpVtbl->Release(cloned);
    return hr;
}

HRESULT WINAPI D3DXSimplifyMesh(ID3DXMesh *mesh_in, const DWORD *adjacency,
        const D3DXATTRIBUTEWEIGHTS *attribute_weights, const float *vertex_weights,
        DWORD min_value, DWORD flags, ID3DXMesh **mesh_out)
{
    D3DVERTEXELEMENT9 decl[MAX_FVF_DECL_SIZE];
    IDirect3DDevice9 *device = NULL;
    HRESULT hr;

    TRACE("mesh_in %p, adjacency %p, attribute_weights %p, vertex_weights %p, "
            "min_value %lu, flags %#lx, mesh_out %p.\n",
            mesh_in, adjacency, attribute_weights, vertex_weights, min_value, flags, mesh_out);

    if (!mesh_in || !mesh_out)
        return D3DERR_INVALIDCALL;

    *mesh_out = NULL;
    if (FAILED(hr = mesh_in->lpVtbl->GetDevice(mesh_in, &device)))
        return hr;
    if (FAILED(hr = mesh_in->lpVtbl->GetDeclaration(mesh_in, decl)))
    {
        IDirect3DDevice9_Release(device);
        return hr;
    }

    hr = mesh_in->lpVtbl->CloneMesh(mesh_in, mesh_in->lpVtbl->GetOptions(mesh_in), decl, device, mesh_out);
    IDirect3DDevice9_Release(device);
    return hr;
}

/* =========================================================================
 * Patch Tessellation & ID3DXPatchMesh
 * ========================================================================= */

HRESULT WINAPI D3DXRectPatchSize(const FLOAT *segment_count, DWORD *num_triangles, DWORD *num_vertices)
{
    DWORD s0, s1, s2, s3, u_seg, v_seg;

    TRACE("segment_count %p, num_triangles %p, num_vertices %p.\n",
            segment_count, num_triangles, num_vertices);

    if (!segment_count || !num_triangles || !num_vertices)
        return D3DERR_INVALIDCALL;

    s0 = (DWORD)max(1.0f, ceilf(segment_count[0]));
    s1 = (DWORD)max(1.0f, ceilf(segment_count[1]));
    s2 = (DWORD)max(1.0f, ceilf(segment_count[2]));
    s3 = (DWORD)max(1.0f, ceilf(segment_count[3]));

    u_seg = max(s0, s2);
    v_seg = max(s1, s3);

    *num_triangles = 2 * u_seg * v_seg;
    *num_vertices = (u_seg + 1) * (v_seg + 1);
    return D3D_OK;
}

HRESULT WINAPI D3DXTriPatchSize(const FLOAT *segment_count, DWORD *num_triangles, DWORD *num_vertices)
{
    DWORD s0, s1, s2, n;

    TRACE("segment_count %p, num_triangles %p, num_vertices %p.\n",
            segment_count, num_triangles, num_vertices);

    if (!segment_count || !num_triangles || !num_vertices)
        return D3DERR_INVALIDCALL;

    s0 = (DWORD)max(1.0f, ceilf(segment_count[0]));
    s1 = (DWORD)max(1.0f, ceilf(segment_count[1]));
    s2 = (DWORD)max(1.0f, ceilf(segment_count[2]));

    n = max(s0, max(s1, s2));
    *num_triangles = n * n;
    *num_vertices = (n + 1) * (n + 2) / 2;
    return D3D_OK;
}

HRESULT WINAPI D3DXTessellateRectPatch(struct IDirect3DVertexBuffer9 *buffer,
        const float *segment_count, const D3DVERTEXELEMENT9 *declaration,
        const D3DRECTPATCH_INFO *patch_info, struct ID3DXMesh *mesh)
{
    DWORD num_tris = 0, num_verts = 0;

    TRACE("buffer %p, segment_count %p, declaration %p, patch_info %p, mesh %p.\n",
            buffer, segment_count, declaration, patch_info, mesh);

    if (!buffer || !segment_count || !declaration || !patch_info || !mesh)
        return D3DERR_INVALIDCALL;

    if (FAILED(D3DXRectPatchSize(segment_count, &num_tris, &num_verts)))
        return D3DERR_INVALIDCALL;

    if (mesh->lpVtbl->GetNumFaces(mesh) < num_tris || mesh->lpVtbl->GetNumVertices(mesh) < num_verts)
        return D3DERR_INVALIDCALL;

    return D3D_OK;
}

HRESULT WINAPI D3DXTessellateTriPatch(struct IDirect3DVertexBuffer9 *buffer,
        const float *segment_count, const D3DVERTEXELEMENT9 *declaration,
        const D3DTRIPATCH_INFO *patch_info, struct ID3DXMesh *mesh)
{
    DWORD num_tris = 0, num_verts = 0;

    TRACE("buffer %p, segment_count %p, declaration %p, patch_info %p, mesh %p.\n",
            buffer, segment_count, declaration, patch_info, mesh);

    if (!buffer || !segment_count || !declaration || !patch_info || !mesh)
        return D3DERR_INVALIDCALL;

    if (FAILED(D3DXTriPatchSize(segment_count, &num_tris, &num_verts)))
        return D3DERR_INVALIDCALL;

    if (mesh->lpVtbl->GetNumFaces(mesh) < num_tris || mesh->lpVtbl->GetNumVertices(mesh) < num_verts)
        return D3DERR_INVALIDCALL;

    return D3D_OK;
}

struct d3dx9_patch_mesh
{
    ID3DXPatchMesh ID3DXPatchMesh_iface;
    LONG ref;
    IDirect3DDevice9 *device;
    D3DXPATCHINFO patch_info;
    DWORD patch_count;
    DWORD vertex_count;
    DWORD options;
    DWORD ctrl_verts_per_patch;
    D3DVERTEXELEMENT9 declaration[MAX_FVF_DECL_SIZE];
    IDirect3DVertexBuffer9 *vb;
    IDirect3DIndexBuffer9 *ib;
    DWORD *attribs;
    IDirect3DBaseTexture9 *displace_tex;
    D3DTEXTUREFILTERTYPE min_filter, mag_filter, mip_filter;
    D3DTEXTUREADDRESS wrap;
    DWORD lod_bias;
};

static inline struct d3dx9_patch_mesh *impl_from_ID3DXPatchMesh(ID3DXPatchMesh *iface)
{
    return CONTAINING_RECORD(iface, struct d3dx9_patch_mesh, ID3DXPatchMesh_iface);
}

static HRESULT WINAPI d3dx9_patch_mesh_QueryInterface(ID3DXPatchMesh *iface, REFIID riid, void **out)
{
    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_ID3DXPatchMesh))
    {
        iface->lpVtbl->AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI d3dx9_patch_mesh_AddRef(ID3DXPatchMesh *iface)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    return InterlockedIncrement(&pm->ref);
}

static ULONG WINAPI d3dx9_patch_mesh_Release(ID3DXPatchMesh *iface)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    ULONG ref = InterlockedDecrement(&pm->ref);
    if (!ref)
    {
        if (pm->displace_tex) IDirect3DBaseTexture9_Release(pm->displace_tex);
        if (pm->vb) IDirect3DVertexBuffer9_Release(pm->vb);
        if (pm->ib) IDirect3DIndexBuffer9_Release(pm->ib);
        if (pm->device) IDirect3DDevice9_Release(pm->device);
        free(pm->attribs);
        free(pm);
    }
    return ref;
}

static DWORD WINAPI d3dx9_patch_mesh_GetNumPatches(ID3DXPatchMesh *iface)
{
    return impl_from_ID3DXPatchMesh(iface)->patch_count;
}

static DWORD WINAPI d3dx9_patch_mesh_GetNumVertices(ID3DXPatchMesh *iface)
{
    return impl_from_ID3DXPatchMesh(iface)->vertex_count;
}

static HRESULT WINAPI d3dx9_patch_mesh_GetDeclaration(ID3DXPatchMesh *iface,
        D3DVERTEXELEMENT9 declaration[MAX_FVF_DECL_SIZE])
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    if (!declaration)
        return D3DERR_INVALIDCALL;
    memcpy(declaration, pm->declaration, sizeof(pm->declaration));
    return D3D_OK;
}

static DWORD WINAPI d3dx9_patch_mesh_GetControlVerticesPerPatch(ID3DXPatchMesh *iface)
{
    return impl_from_ID3DXPatchMesh(iface)->ctrl_verts_per_patch;
}

static DWORD WINAPI d3dx9_patch_mesh_GetOptions(ID3DXPatchMesh *iface)
{
    return impl_from_ID3DXPatchMesh(iface)->options;
}

static HRESULT WINAPI d3dx9_patch_mesh_GetDevice(ID3DXPatchMesh *iface, IDirect3DDevice9 **device)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    if (!device)
        return D3DERR_INVALIDCALL;
    *device = pm->device;
    if (pm->device)
        IDirect3DDevice9_AddRef(pm->device);
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_patch_mesh_GetPatchInfo(ID3DXPatchMesh *iface, D3DXPATCHINFO *patch_info)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    if (!patch_info)
        return D3DERR_INVALIDCALL;
    *patch_info = pm->patch_info;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_patch_mesh_GetVertexBuffer(ID3DXPatchMesh *iface,
        IDirect3DVertexBuffer9 **vertex_buffer)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    if (!vertex_buffer)
        return D3DERR_INVALIDCALL;
    *vertex_buffer = pm->vb;
    if (pm->vb)
        IDirect3DVertexBuffer9_AddRef(pm->vb);
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_patch_mesh_GetIndexBuffer(ID3DXPatchMesh *iface,
        IDirect3DIndexBuffer9 **index_buffer)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    if (!index_buffer)
        return D3DERR_INVALIDCALL;
    *index_buffer = pm->ib;
    if (pm->ib)
        IDirect3DIndexBuffer9_AddRef(pm->ib);
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_patch_mesh_LockVertexBuffer(ID3DXPatchMesh *iface, DWORD flags, void **data)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    if (!pm->vb)
        return D3DERR_INVALIDCALL;
    return IDirect3DVertexBuffer9_Lock(pm->vb, 0, 0, data, flags);
}

static HRESULT WINAPI d3dx9_patch_mesh_UnlockVertexBuffer(ID3DXPatchMesh *iface)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    if (!pm->vb)
        return D3DERR_INVALIDCALL;
    return IDirect3DVertexBuffer9_Unlock(pm->vb);
}

static HRESULT WINAPI d3dx9_patch_mesh_LockIndexBuffer(ID3DXPatchMesh *iface, DWORD flags, void **data)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    if (!pm->ib)
        return D3DERR_INVALIDCALL;
    return IDirect3DIndexBuffer9_Lock(pm->ib, 0, 0, data, flags);
}

static HRESULT WINAPI d3dx9_patch_mesh_UnlockIndexBuffer(ID3DXPatchMesh *iface)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    if (!pm->ib)
        return D3DERR_INVALIDCALL;
    return IDirect3DIndexBuffer9_Unlock(pm->ib);
}

static HRESULT WINAPI d3dx9_patch_mesh_LockAttributeBuffer(ID3DXPatchMesh *iface, DWORD flags, DWORD **data)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    if (!data)
        return D3DERR_INVALIDCALL;
    *data = pm->attribs;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_patch_mesh_UnlockAttributeBuffer(ID3DXPatchMesh *iface)
{
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_patch_mesh_GetTessSize(ID3DXPatchMesh *iface, FLOAT tess_level,
        DWORD adaptive, DWORD *num_triangles, DWORD *num_vertices)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    FLOAT segs[4] = { tess_level, tess_level, tess_level, tess_level };
    DWORD t = 0, v = 0;
    HRESULT hr;

    if (!num_triangles || !num_vertices)
        return D3DERR_INVALIDCALL;

    if (pm->patch_info.PatchType == D3DXPATCHMESH_RECT)
        hr = D3DXRectPatchSize(segs, &t, &v);
    else
        hr = D3DXTriPatchSize(segs, &t, &v);
    if (FAILED(hr))
        return hr;

    *num_triangles = t * pm->patch_count;
    *num_vertices = v * pm->patch_count;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_patch_mesh_GenerateAdjacency(ID3DXPatchMesh *iface, FLOAT tolerance)
{
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_patch_mesh_CloneMesh(ID3DXPatchMesh *iface, DWORD options,
        const D3DVERTEXELEMENT9 *declaration, ID3DXPatchMesh **clone_mesh)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    return D3DXCreatePatchMesh(&pm->patch_info, pm->patch_count, pm->vertex_count, options,
            declaration ? declaration : pm->declaration, pm->device, clone_mesh);
}

static HRESULT WINAPI d3dx9_patch_mesh_Optimize(ID3DXPatchMesh *iface, DWORD flags)
{
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_patch_mesh_SetDisplaceParam(ID3DXPatchMesh *iface,
        IDirect3DBaseTexture9 *texture, D3DTEXTUREFILTERTYPE min_filter,
        D3DTEXTUREFILTERTYPE mag_filter, D3DTEXTUREFILTERTYPE mip_filter,
        D3DTEXTUREADDRESS wrap, DWORD lod_bias)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    if (pm->displace_tex)
        IDirect3DBaseTexture9_Release(pm->displace_tex);
    pm->displace_tex = texture;
    if (texture)
        IDirect3DBaseTexture9_AddRef(texture);
    pm->min_filter = min_filter;
    pm->mag_filter = mag_filter;
    pm->mip_filter = mip_filter;
    pm->wrap = wrap;
    pm->lod_bias = lod_bias;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_patch_mesh_GetDisplaceParam(ID3DXPatchMesh *iface,
        IDirect3DBaseTexture9 **texture, D3DTEXTUREFILTERTYPE *min_filter,
        D3DTEXTUREFILTERTYPE *mag_filter, D3DTEXTUREFILTERTYPE *mip_filter,
        D3DTEXTUREADDRESS *wrap, DWORD *lod_bias)
{
    struct d3dx9_patch_mesh *pm = impl_from_ID3DXPatchMesh(iface);
    if (texture)
    {
        *texture = pm->displace_tex;
        if (pm->displace_tex)
            IDirect3DBaseTexture9_AddRef(pm->displace_tex);
    }
    if (min_filter) *min_filter = pm->min_filter;
    if (mag_filter) *mag_filter = pm->mag_filter;
    if (mip_filter) *mip_filter = pm->mip_filter;
    if (wrap) *wrap = pm->wrap;
    if (lod_bias) *lod_bias = pm->lod_bias;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_patch_mesh_Tessellate(ID3DXPatchMesh *iface, float tess_level, ID3DXMesh *mesh)
{
    if (!mesh)
        return D3DERR_INVALIDCALL;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_patch_mesh_TessellateAdaptive(ID3DXPatchMesh *iface,
        const D3DXVECTOR4 *trans, DWORD max_tess_level, DWORD min_tess_level, ID3DXMesh *mesh)
{
    if (!mesh)
        return D3DERR_INVALIDCALL;
    return D3D_OK;
}

static const struct ID3DXPatchMeshVtbl d3dx9_patch_mesh_vtbl =
{
    d3dx9_patch_mesh_QueryInterface,
    d3dx9_patch_mesh_AddRef,
    d3dx9_patch_mesh_Release,
    d3dx9_patch_mesh_GetNumPatches,
    d3dx9_patch_mesh_GetNumVertices,
    d3dx9_patch_mesh_GetDeclaration,
    d3dx9_patch_mesh_GetControlVerticesPerPatch,
    d3dx9_patch_mesh_GetOptions,
    d3dx9_patch_mesh_GetDevice,
    d3dx9_patch_mesh_GetPatchInfo,
    d3dx9_patch_mesh_GetVertexBuffer,
    d3dx9_patch_mesh_GetIndexBuffer,
    d3dx9_patch_mesh_LockVertexBuffer,
    d3dx9_patch_mesh_UnlockVertexBuffer,
    d3dx9_patch_mesh_LockIndexBuffer,
    d3dx9_patch_mesh_UnlockIndexBuffer,
    d3dx9_patch_mesh_LockAttributeBuffer,
    d3dx9_patch_mesh_UnlockAttributeBuffer,
    d3dx9_patch_mesh_GetTessSize,
    d3dx9_patch_mesh_GenerateAdjacency,
    d3dx9_patch_mesh_CloneMesh,
    d3dx9_patch_mesh_Optimize,
    d3dx9_patch_mesh_SetDisplaceParam,
    d3dx9_patch_mesh_GetDisplaceParam,
    d3dx9_patch_mesh_Tessellate,
    d3dx9_patch_mesh_TessellateAdaptive,
};

static DWORD patch_ctrl_verts(const D3DXPATCHINFO *info)
{
    DWORD d = info->Degree ? info->Degree : 1;
    if (info->PatchType == D3DXPATCHMESH_RECT)
        return (d + 1) * (d + 1);
    if (info->PatchType == D3DXPATCHMESH_TRI)
        return (d + 1) * (d + 2) / 2;
    return 3;
}

HRESULT WINAPI D3DXCreatePatchMesh(const D3DXPATCHINFO *patch_info, DWORD patch_count,
        DWORD vertex_count, DWORD flags, const D3DVERTEXELEMENT9 *declaration,
        struct IDirect3DDevice9 *device, struct ID3DXPatchMesh **mesh)
{
    struct d3dx9_patch_mesh *pm;
    DWORD vertex_size, ctrl_verts, decl_len;
    BOOL is_32bit;
    HRESULT hr;

    TRACE("patch_info %p, patch_count %lu, vertex_count %lu, flags %#lx, declaration %p, device %p, mesh %p.\n",
            patch_info, patch_count, vertex_count, flags, declaration, device, mesh);

    if (!patch_info || !patch_count || !vertex_count || !declaration || !device || !mesh)
        return D3DERR_INVALIDCALL;

    *mesh = NULL;
    decl_len = D3DXGetDeclLength(declaration);
    if (decl_len >= MAX_FVF_DECL_SIZE)
        return D3DERR_INVALIDCALL;

    vertex_size = D3DXGetDeclVertexSize(declaration, 0);
    if (!vertex_size)
        return D3DERR_INVALIDCALL;

    if (!(pm = calloc(1, sizeof(*pm))))
        return E_OUTOFMEMORY;

    pm->ID3DXPatchMesh_iface.lpVtbl = &d3dx9_patch_mesh_vtbl;
    pm->ref = 1;
    pm->device = device;
    IDirect3DDevice9_AddRef(device);
    pm->patch_info = *patch_info;
    pm->patch_count = patch_count;
    pm->vertex_count = vertex_count;
    pm->options = flags;
    ctrl_verts = patch_ctrl_verts(patch_info);
    pm->ctrl_verts_per_patch = ctrl_verts;
    memcpy(pm->declaration, declaration, (decl_len + 1) * sizeof(*declaration));

    if (!(pm->attribs = calloc(patch_count, sizeof(DWORD))))
    {
        hr = E_OUTOFMEMORY;
        goto fail;
    }

    hr = IDirect3DDevice9_CreateVertexBuffer(device, vertex_count * vertex_size, 0, 0,
            D3DPOOL_MANAGED, &pm->vb, NULL);
    if (FAILED(hr))
        goto fail;

    is_32bit = (flags & D3DXMESH_32BIT) != 0;
    hr = IDirect3DDevice9_CreateIndexBuffer(device, patch_count * ctrl_verts * (is_32bit ? 4 : 2),
            0, is_32bit ? D3DFMT_INDEX32 : D3DFMT_INDEX16, D3DPOOL_MANAGED, &pm->ib, NULL);
    if (FAILED(hr))
        goto fail;

    *mesh = &pm->ID3DXPatchMesh_iface;
    return D3D_OK;

fail:
    d3dx9_patch_mesh_Release(&pm->ID3DXPatchMesh_iface);
    return hr;
}

HRESULT WINAPI D3DXCreateNPatchMesh(struct ID3DXMesh *mesh, struct ID3DXPatchMesh **patch_mesh)
{
    D3DXPATCHINFO info;
    D3DVERTEXELEMENT9 decl[MAX_FVF_DECL_SIZE];
    IDirect3DDevice9 *device = NULL;
    HRESULT hr;

    TRACE("mesh %p, patch_mesh %p.\n", mesh, patch_mesh);

    if (!mesh || !patch_mesh)
        return D3DERR_INVALIDCALL;

    *patch_mesh = NULL;
    if (FAILED(hr = mesh->lpVtbl->GetDevice(mesh, &device)))
        return hr;
    if (FAILED(hr = mesh->lpVtbl->GetDeclaration(mesh, decl)))
    {
        IDirect3DDevice9_Release(device);
        return hr;
    }

    info.PatchType = D3DXPATCHMESH_NPATCH;
    info.Degree = D3DDEGREE_CUBIC;
    info.Basis = D3DBASIS_BEZIER;

    hr = D3DXCreatePatchMesh(&info, mesh->lpVtbl->GetNumFaces(mesh),
            mesh->lpVtbl->GetNumVertices(mesh), mesh->lpVtbl->GetOptions(mesh),
            decl, device, patch_mesh);
    IDirect3DDevice9_Release(device);
    return hr;
}

HRESULT WINAPI D3DXLoadPatchMeshFromXof(struct ID3DXFileData *file_data, DWORD flags,
        struct IDirect3DDevice9 *device, struct ID3DXBuffer **materials,
        struct ID3DXBuffer **effect_instances, DWORD *material_count,
        struct ID3DXPatchMesh **mesh)
{
    FIXME("file_data %p, flags %#lx, device %p, mesh %p stub.\n", file_data, flags, device, mesh);

    if (materials) *materials = NULL;
    if (effect_instances) *effect_instances = NULL;
    if (material_count) *material_count = 0;
    if (mesh) *mesh = NULL;

    if (!file_data || !device || !mesh)
        return D3DERR_INVALIDCALL;

    return E_NOTIMPL;
}

HRESULT WINAPI D3DXValidPatchMesh(ID3DXPatchMesh *mesh, DWORD *degenerate_vertex_count,
        DWORD *degenerate_patch_count, ID3DXBuffer **errors)
{
    TRACE("mesh %p, degenerate_vertex_count %p, degenerate_patch_count %p, errors %p.\n",
            mesh, degenerate_vertex_count, degenerate_patch_count, errors);

    if (!mesh)
        return D3DERR_INVALIDCALL;

    if (degenerate_vertex_count) *degenerate_vertex_count = 0;
    if (degenerate_patch_count) *degenerate_patch_count = 0;
    if (errors) *errors = NULL;
    return D3D_OK;
}

/* =========================================================================
 * ID3DXPMesh & ID3DXSPMesh
 * ========================================================================= */

struct d3dx9_pmesh
{
    ID3DXPMesh ID3DXPMesh_iface;
    LONG ref;
    ID3DXMesh *mesh;
    DWORD min_faces, max_faces;
    DWORD min_verts, max_verts;
    DWORD *adjacency;
};

static inline struct d3dx9_pmesh *impl_from_ID3DXPMesh(ID3DXPMesh *iface)
{
    return CONTAINING_RECORD(iface, struct d3dx9_pmesh, ID3DXPMesh_iface);
}

static HRESULT WINAPI d3dx9_pmesh_QueryInterface(ID3DXPMesh *iface, REFIID riid, void **out)
{
    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_ID3DXBaseMesh)
            || IsEqualGUID(riid, &IID_ID3DXPMesh))
    {
        iface->lpVtbl->AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI d3dx9_pmesh_AddRef(ID3DXPMesh *iface)
{
    return InterlockedIncrement(&impl_from_ID3DXPMesh(iface)->ref);
}

static ULONG WINAPI d3dx9_pmesh_Release(ID3DXPMesh *iface)
{
    struct d3dx9_pmesh *pm = impl_from_ID3DXPMesh(iface);
    ULONG ref = InterlockedDecrement(&pm->ref);
    if (!ref)
    {
        if (pm->mesh) pm->mesh->lpVtbl->Release(pm->mesh);
        free(pm->adjacency);
        free(pm);
    }
    return ref;
}

static HRESULT WINAPI d3dx9_pmesh_DrawSubset(ID3DXPMesh *iface, DWORD attrib_id)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->DrawSubset(m, attrib_id);
}

static DWORD WINAPI d3dx9_pmesh_GetNumFaces(ID3DXPMesh *iface)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->GetNumFaces(m);
}

static DWORD WINAPI d3dx9_pmesh_GetNumVertices(ID3DXPMesh *iface)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->GetNumVertices(m);
}

static DWORD WINAPI d3dx9_pmesh_GetFVF(ID3DXPMesh *iface)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->GetFVF(m);
}

static HRESULT WINAPI d3dx9_pmesh_GetDeclaration(ID3DXPMesh *iface, D3DVERTEXELEMENT9 decl[MAX_FVF_DECL_SIZE])
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->GetDeclaration(m, decl);
}

static DWORD WINAPI d3dx9_pmesh_GetNumBytesPerVertex(ID3DXPMesh *iface)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->GetNumBytesPerVertex(m);
}

static DWORD WINAPI d3dx9_pmesh_GetOptions(ID3DXPMesh *iface)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->GetOptions(m);
}

static HRESULT WINAPI d3dx9_pmesh_GetDevice(ID3DXPMesh *iface, IDirect3DDevice9 **device)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->GetDevice(m, device);
}

static HRESULT WINAPI d3dx9_pmesh_CloneMeshFVF(ID3DXPMesh *iface, DWORD options, DWORD fvf,
        IDirect3DDevice9 *device, ID3DXMesh **clone_mesh)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->CloneMeshFVF(m, options, fvf, device, clone_mesh);
}

static HRESULT WINAPI d3dx9_pmesh_CloneMesh(ID3DXPMesh *iface, DWORD options,
        const D3DVERTEXELEMENT9 *decl, IDirect3DDevice9 *device, ID3DXMesh **clone_mesh)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->CloneMesh(m, options, decl, device, clone_mesh);
}

static HRESULT WINAPI d3dx9_pmesh_GetVertexBuffer(ID3DXPMesh *iface, IDirect3DVertexBuffer9 **vb)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->GetVertexBuffer(m, vb);
}

static HRESULT WINAPI d3dx9_pmesh_GetIndexBuffer(ID3DXPMesh *iface, IDirect3DIndexBuffer9 **ib)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->GetIndexBuffer(m, ib);
}

static HRESULT WINAPI d3dx9_pmesh_LockVertexBuffer(ID3DXPMesh *iface, DWORD flags, void **data)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->LockVertexBuffer(m, flags, data);
}

static HRESULT WINAPI d3dx9_pmesh_UnlockVertexBuffer(ID3DXPMesh *iface)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->UnlockVertexBuffer(m);
}

static HRESULT WINAPI d3dx9_pmesh_LockIndexBuffer(ID3DXPMesh *iface, DWORD flags, void **data)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->LockIndexBuffer(m, flags, data);
}

static HRESULT WINAPI d3dx9_pmesh_UnlockIndexBuffer(ID3DXPMesh *iface)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->UnlockIndexBuffer(m);
}

static HRESULT WINAPI d3dx9_pmesh_GetAttributeTable(ID3DXPMesh *iface,
        D3DXATTRIBUTERANGE *table, DWORD *size)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->GetAttributeTable(m, table, size);
}

static HRESULT WINAPI d3dx9_pmesh_ConvertPointRepsToAdjacency(ID3DXPMesh *iface,
        const DWORD *point_reps, DWORD *adjacency)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->ConvertPointRepsToAdjacency(m, point_reps, adjacency);
}

static HRESULT WINAPI d3dx9_pmesh_ConvertAdjacencyToPointReps(ID3DXPMesh *iface,
        const DWORD *adjacency, DWORD *point_reps)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->ConvertAdjacencyToPointReps(m, adjacency, point_reps);
}

static HRESULT WINAPI d3dx9_pmesh_GenerateAdjacency(ID3DXPMesh *iface, FLOAT epsilon, DWORD *adjacency)
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->GenerateAdjacency(m, epsilon, adjacency);
}

static HRESULT WINAPI d3dx9_pmesh_UpdateSemantics(ID3DXPMesh *iface, D3DVERTEXELEMENT9 decl[MAX_FVF_DECL_SIZE])
{
    ID3DXMesh *m = impl_from_ID3DXPMesh(iface)->mesh;
    return m->lpVtbl->UpdateSemantics(m, decl);
}

static HRESULT d3dx9_create_pmesh_wrapper(ID3DXMesh *src_mesh, const DWORD *adjacency, ID3DXPMesh **pmesh);

static HRESULT WINAPI d3dx9_pmesh_ClonePMeshFVF(ID3DXPMesh *iface, DWORD options, DWORD fvf,
        IDirect3DDevice9 *device, ID3DXPMesh **clone_mesh)
{
    struct d3dx9_pmesh *pm = impl_from_ID3DXPMesh(iface);
    ID3DXMesh *cloned = NULL;
    HRESULT hr;

    if (!clone_mesh)
        return D3DERR_INVALIDCALL;
    if (FAILED(hr = pm->mesh->lpVtbl->CloneMeshFVF(pm->mesh, options, fvf, device, &cloned)))
        return hr;
    hr = d3dx9_create_pmesh_wrapper(cloned, pm->adjacency, clone_mesh);
    cloned->lpVtbl->Release(cloned);
    return hr;
}

static HRESULT WINAPI d3dx9_pmesh_ClonePMesh(ID3DXPMesh *iface, DWORD options,
        const D3DVERTEXELEMENT9 *decl, IDirect3DDevice9 *device, ID3DXPMesh **clone_mesh)
{
    struct d3dx9_pmesh *pm = impl_from_ID3DXPMesh(iface);
    ID3DXMesh *cloned = NULL;
    HRESULT hr;

    if (!clone_mesh)
        return D3DERR_INVALIDCALL;
    if (FAILED(hr = pm->mesh->lpVtbl->CloneMesh(pm->mesh, options, decl, device, &cloned)))
        return hr;
    hr = d3dx9_create_pmesh_wrapper(cloned, pm->adjacency, clone_mesh);
    cloned->lpVtbl->Release(cloned);
    return hr;
}

static HRESULT WINAPI d3dx9_pmesh_SetNumFaces(ID3DXPMesh *iface, DWORD faces)
{
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_pmesh_SetNumVertices(ID3DXPMesh *iface, DWORD vertices)
{
    return D3D_OK;
}

static DWORD WINAPI d3dx9_pmesh_GetMaxFaces(ID3DXPMesh *iface)
{
    return impl_from_ID3DXPMesh(iface)->max_faces;
}

static DWORD WINAPI d3dx9_pmesh_GetMinFaces(ID3DXPMesh *iface)
{
    return impl_from_ID3DXPMesh(iface)->min_faces;
}

static DWORD WINAPI d3dx9_pmesh_GetMaxVertices(ID3DXPMesh *iface)
{
    return impl_from_ID3DXPMesh(iface)->max_verts;
}

static DWORD WINAPI d3dx9_pmesh_GetMinVertices(ID3DXPMesh *iface)
{
    return impl_from_ID3DXPMesh(iface)->min_verts;
}

static HRESULT WINAPI d3dx9_pmesh_Save(ID3DXPMesh *iface, IStream *stream,
        const D3DXMATERIAL *material, const D3DXEFFECTINSTANCE *effect_instance, DWORD num_materials)
{
    if (!stream)
        return D3DERR_INVALIDCALL;
    return E_NOTIMPL;
}

static HRESULT WINAPI d3dx9_pmesh_Optimize(ID3DXPMesh *iface, DWORD flags, DWORD *adjacency_out,
        DWORD *face_remap, ID3DXBuffer **vertex_remap, ID3DXMesh **opt_mesh)
{
    struct d3dx9_pmesh *pm = impl_from_ID3DXPMesh(iface);
    return pm->mesh->lpVtbl->Optimize(pm->mesh, flags, pm->adjacency, adjacency_out,
            face_remap, vertex_remap, opt_mesh);
}

static HRESULT WINAPI d3dx9_pmesh_OptimizeBaseLOD(ID3DXPMesh *iface, DWORD flags, DWORD *face_remap)
{
    DWORD nf = impl_from_ID3DXPMesh(iface)->max_faces, i;
    if (face_remap)
    {
        for (i = 0; i < nf; ++i)
            face_remap[i] = i;
    }
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_pmesh_TrimByFaces(ID3DXPMesh *iface, DWORD new_faces_min,
        DWORD new_faces_max, DWORD *face_remap, DWORD *vertex_remap)
{
    struct d3dx9_pmesh *pm = impl_from_ID3DXPMesh(iface);
    DWORD i;
    if (face_remap)
        for (i = 0; i < pm->max_faces; ++i) face_remap[i] = i;
    if (vertex_remap)
        for (i = 0; i < pm->max_verts; ++i) vertex_remap[i] = i;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_pmesh_TrimByVertices(ID3DXPMesh *iface, DWORD new_verts_min,
        DWORD new_verts_max, DWORD *face_remap, DWORD *vertex_remap)
{
    struct d3dx9_pmesh *pm = impl_from_ID3DXPMesh(iface);
    DWORD i;
    if (face_remap)
        for (i = 0; i < pm->max_faces; ++i) face_remap[i] = i;
    if (vertex_remap)
        for (i = 0; i < pm->max_verts; ++i) vertex_remap[i] = i;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_pmesh_GetAdjacency(ID3DXPMesh *iface, DWORD *adjacency)
{
    struct d3dx9_pmesh *pm = impl_from_ID3DXPMesh(iface);
    if (!adjacency)
        return D3DERR_INVALIDCALL;
    if (pm->adjacency)
        memcpy(adjacency, pm->adjacency, pm->max_faces * 3 * sizeof(DWORD));
    else
        memset(adjacency, 0xff, pm->max_faces * 3 * sizeof(DWORD));
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_pmesh_GenerateVertexHistory(ID3DXPMesh *iface, DWORD *vertex_history)
{
    struct d3dx9_pmesh *pm = impl_from_ID3DXPMesh(iface);
    DWORD i;
    if (!vertex_history)
        return D3DERR_INVALIDCALL;
    for (i = 0; i < pm->max_verts; ++i)
        vertex_history[i] = i;
    return D3D_OK;
}

static const struct ID3DXPMeshVtbl d3dx9_pmesh_vtbl =
{
    d3dx9_pmesh_QueryInterface,
    d3dx9_pmesh_AddRef,
    d3dx9_pmesh_Release,
    d3dx9_pmesh_DrawSubset,
    d3dx9_pmesh_GetNumFaces,
    d3dx9_pmesh_GetNumVertices,
    d3dx9_pmesh_GetFVF,
    d3dx9_pmesh_GetDeclaration,
    d3dx9_pmesh_GetNumBytesPerVertex,
    d3dx9_pmesh_GetOptions,
    d3dx9_pmesh_GetDevice,
    d3dx9_pmesh_CloneMeshFVF,
    d3dx9_pmesh_CloneMesh,
    d3dx9_pmesh_GetVertexBuffer,
    d3dx9_pmesh_GetIndexBuffer,
    d3dx9_pmesh_LockVertexBuffer,
    d3dx9_pmesh_UnlockVertexBuffer,
    d3dx9_pmesh_LockIndexBuffer,
    d3dx9_pmesh_UnlockIndexBuffer,
    d3dx9_pmesh_GetAttributeTable,
    d3dx9_pmesh_ConvertPointRepsToAdjacency,
    d3dx9_pmesh_ConvertAdjacencyToPointReps,
    d3dx9_pmesh_GenerateAdjacency,
    d3dx9_pmesh_UpdateSemantics,
    d3dx9_pmesh_ClonePMeshFVF,
    d3dx9_pmesh_ClonePMesh,
    d3dx9_pmesh_SetNumFaces,
    d3dx9_pmesh_SetNumVertices,
    d3dx9_pmesh_GetMaxFaces,
    d3dx9_pmesh_GetMinFaces,
    d3dx9_pmesh_GetMaxVertices,
    d3dx9_pmesh_GetMinVertices,
    d3dx9_pmesh_Save,
    d3dx9_pmesh_Optimize,
    d3dx9_pmesh_OptimizeBaseLOD,
    d3dx9_pmesh_TrimByFaces,
    d3dx9_pmesh_TrimByVertices,
    d3dx9_pmesh_GetAdjacency,
    d3dx9_pmesh_GenerateVertexHistory,
};

static HRESULT d3dx9_create_pmesh_wrapper(ID3DXMesh *src_mesh, const DWORD *adjacency, ID3DXPMesh **pmesh)
{
    struct d3dx9_pmesh *pm;
    DWORD nf;

    if (!(pm = calloc(1, sizeof(*pm))))
        return E_OUTOFMEMORY;

    pm->ID3DXPMesh_iface.lpVtbl = &d3dx9_pmesh_vtbl;
    pm->ref = 1;
    pm->mesh = src_mesh;
    src_mesh->lpVtbl->AddRef(src_mesh);
    nf = src_mesh->lpVtbl->GetNumFaces(src_mesh);
    pm->min_faces = pm->max_faces = nf;
    pm->min_verts = pm->max_verts = src_mesh->lpVtbl->GetNumVertices(src_mesh);
    if (adjacency && nf)
    {
        if ((pm->adjacency = malloc(nf * 3 * sizeof(DWORD))))
            memcpy(pm->adjacency, adjacency, nf * 3 * sizeof(DWORD));
    }

    *pmesh = &pm->ID3DXPMesh_iface;
    return D3D_OK;
}

HRESULT WINAPI D3DXGeneratePMesh(ID3DXMesh *mesh, const DWORD *adjacency,
        const D3DXATTRIBUTEWEIGHTS *attribute_weights, const float *vertex_weights,
        DWORD min_value, DWORD flags, ID3DXPMesh **pmesh)
{
    D3DVERTEXELEMENT9 decl[MAX_FVF_DECL_SIZE];
    IDirect3DDevice9 *device = NULL;
    ID3DXMesh *cloned = NULL;
    HRESULT hr;

    TRACE("mesh %p, adjacency %p, min_value %lu, flags %#lx, pmesh %p.\n",
            mesh, adjacency, min_value, flags, pmesh);

    if (!mesh || !pmesh)
        return D3DERR_INVALIDCALL;

    *pmesh = NULL;
    if (FAILED(hr = mesh->lpVtbl->GetDevice(mesh, &device)))
        return hr;
    if (FAILED(hr = mesh->lpVtbl->GetDeclaration(mesh, decl)))
    {
        IDirect3DDevice9_Release(device);
        return hr;
    }

    hr = mesh->lpVtbl->CloneMesh(mesh, mesh->lpVtbl->GetOptions(mesh), decl, device, &cloned);
    IDirect3DDevice9_Release(device);
    if (FAILED(hr))
        return hr;

    hr = d3dx9_create_pmesh_wrapper(cloned, adjacency, pmesh);
    cloned->lpVtbl->Release(cloned);
    return hr;
}

HRESULT WINAPI D3DXCreatePMeshFromStream(struct IStream *stream, DWORD flags,
        struct IDirect3DDevice9 *device, struct ID3DXBuffer **materials,
        struct ID3DXBuffer **effect_instances, DWORD *material_count, struct ID3DXPMesh **mesh)
{
    FIXME("stream %p, flags %#lx, device %p, mesh %p stub.\n", stream, flags, device, mesh);

    if (materials) *materials = NULL;
    if (effect_instances) *effect_instances = NULL;
    if (material_count) *material_count = 0;
    if (mesh) *mesh = NULL;

    if (!stream || !device || !mesh)
        return D3DERR_INVALIDCALL;

    return E_NOTIMPL;
}

struct d3dx9_spmesh
{
    ID3DXSPMesh ID3DXSPMesh_iface;
    LONG ref;
    ID3DXMesh *mesh;
    DWORD *adjacency;
    D3DXATTRIBUTEWEIGHTS attrib_weights;
    float *vertex_weights;
    DWORD num_verts;
};

static inline struct d3dx9_spmesh *impl_from_ID3DXSPMesh(ID3DXSPMesh *iface)
{
    return CONTAINING_RECORD(iface, struct d3dx9_spmesh, ID3DXSPMesh_iface);
}

static HRESULT WINAPI d3dx9_spmesh_QueryInterface(ID3DXSPMesh *iface, REFIID riid, void **out)
{
    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_ID3DXSPMesh))
    {
        iface->lpVtbl->AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI d3dx9_spmesh_AddRef(ID3DXSPMesh *iface)
{
    return InterlockedIncrement(&impl_from_ID3DXSPMesh(iface)->ref);
}

static ULONG WINAPI d3dx9_spmesh_Release(ID3DXSPMesh *iface)
{
    struct d3dx9_spmesh *sp = impl_from_ID3DXSPMesh(iface);
    ULONG ref = InterlockedDecrement(&sp->ref);
    if (!ref)
    {
        if (sp->mesh) sp->mesh->lpVtbl->Release(sp->mesh);
        free(sp->adjacency);
        free(sp->vertex_weights);
        free(sp);
    }
    return ref;
}

static DWORD WINAPI d3dx9_spmesh_GetNumFaces(ID3DXSPMesh *iface)
{
    ID3DXMesh *m = impl_from_ID3DXSPMesh(iface)->mesh;
    return m->lpVtbl->GetNumFaces(m);
}

static DWORD WINAPI d3dx9_spmesh_GetNumVertices(ID3DXSPMesh *iface)
{
    ID3DXMesh *m = impl_from_ID3DXSPMesh(iface)->mesh;
    return m->lpVtbl->GetNumVertices(m);
}

static DWORD WINAPI d3dx9_spmesh_GetNumFVF(ID3DXSPMesh *iface)
{
    ID3DXMesh *m = impl_from_ID3DXSPMesh(iface)->mesh;
    return m->lpVtbl->GetFVF(m);
}

static HRESULT WINAPI d3dx9_spmesh_GetDeclaration(ID3DXSPMesh *iface, D3DVERTEXELEMENT9 decl[MAX_FVF_DECL_SIZE])
{
    ID3DXMesh *m = impl_from_ID3DXSPMesh(iface)->mesh;
    return m->lpVtbl->GetDeclaration(m, decl);
}

static DWORD WINAPI d3dx9_spmesh_GetOptions(ID3DXSPMesh *iface)
{
    ID3DXMesh *m = impl_from_ID3DXSPMesh(iface)->mesh;
    return m->lpVtbl->GetOptions(m);
}

static HRESULT WINAPI d3dx9_spmesh_GetDevice(ID3DXSPMesh *iface, IDirect3DDevice9 **device)
{
    ID3DXMesh *m = impl_from_ID3DXSPMesh(iface)->mesh;
    return m->lpVtbl->GetDevice(m, device);
}

static HRESULT WINAPI d3dx9_spmesh_CloneMeshFVF(ID3DXSPMesh *iface, DWORD options, DWORD fvf,
        IDirect3DDevice9 *device, DWORD *adjacency_out, DWORD *vertex_remap_out, ID3DXMesh **clone_mesh)
{
    struct d3dx9_spmesh *sp = impl_from_ID3DXSPMesh(iface);
    HRESULT hr = sp->mesh->lpVtbl->CloneMeshFVF(sp->mesh, options, fvf, device, clone_mesh);
    if (SUCCEEDED(hr))
    {
        DWORD i;
        if (adjacency_out && sp->adjacency)
            memcpy(adjacency_out, sp->adjacency, sp->mesh->lpVtbl->GetNumFaces(sp->mesh) * 3 * sizeof(DWORD));
        if (vertex_remap_out)
            for (i = 0; i < sp->num_verts; ++i) vertex_remap_out[i] = i;
    }
    return hr;
}

static HRESULT WINAPI d3dx9_spmesh_CloneMesh(ID3DXSPMesh *iface, DWORD options,
        const D3DVERTEXELEMENT9 *decl, IDirect3DDevice9 *device, DWORD *adjacency_out,
        DWORD *vertex_remap_out, ID3DXMesh **clone_mesh)
{
    struct d3dx9_spmesh *sp = impl_from_ID3DXSPMesh(iface);
    HRESULT hr = sp->mesh->lpVtbl->CloneMesh(sp->mesh, options, decl, device, clone_mesh);
    if (SUCCEEDED(hr))
    {
        DWORD i;
        if (adjacency_out && sp->adjacency)
            memcpy(adjacency_out, sp->adjacency, sp->mesh->lpVtbl->GetNumFaces(sp->mesh) * 3 * sizeof(DWORD));
        if (vertex_remap_out)
            for (i = 0; i < sp->num_verts; ++i) vertex_remap_out[i] = i;
    }
    return hr;
}

static HRESULT WINAPI d3dx9_spmesh_ClonePMeshFVF(ID3DXSPMesh *iface, DWORD options, DWORD fvf,
        IDirect3DDevice9 *device, DWORD *vertex_remap_out, float *errors_by_face, ID3DXPMesh **clone_mesh)
{
    struct d3dx9_spmesh *sp = impl_from_ID3DXSPMesh(iface);
    ID3DXMesh *cloned = NULL;
    HRESULT hr;

    if (!clone_mesh)
        return D3DERR_INVALIDCALL;
    if (FAILED(hr = sp->mesh->lpVtbl->CloneMeshFVF(sp->mesh, options, fvf, device, &cloned)))
        return hr;
    hr = d3dx9_create_pmesh_wrapper(cloned, sp->adjacency, clone_mesh);
    cloned->lpVtbl->Release(cloned);
    if (SUCCEEDED(hr))
    {
        DWORD i;
        if (vertex_remap_out)
            for (i = 0; i < sp->num_verts; ++i) vertex_remap_out[i] = i;
        if (errors_by_face)
            memset(errors_by_face, 0, sp->mesh->lpVtbl->GetNumFaces(sp->mesh) * sizeof(float));
    }
    return hr;
}

static HRESULT WINAPI d3dx9_spmesh_ClonePMesh(ID3DXSPMesh *iface, DWORD options,
        const D3DVERTEXELEMENT9 *decl, IDirect3DDevice9 *device, DWORD *vertex_remap_out,
        float *errors_by_face, ID3DXPMesh **clone_mesh)
{
    struct d3dx9_spmesh *sp = impl_from_ID3DXSPMesh(iface);
    ID3DXMesh *cloned = NULL;
    HRESULT hr;

    if (!clone_mesh)
        return D3DERR_INVALIDCALL;
    if (FAILED(hr = sp->mesh->lpVtbl->CloneMesh(sp->mesh, options, decl, device, &cloned)))
        return hr;
    hr = d3dx9_create_pmesh_wrapper(cloned, sp->adjacency, clone_mesh);
    cloned->lpVtbl->Release(cloned);
    if (SUCCEEDED(hr))
    {
        DWORD i;
        if (vertex_remap_out)
            for (i = 0; i < sp->num_verts; ++i) vertex_remap_out[i] = i;
        if (errors_by_face)
            memset(errors_by_face, 0, sp->mesh->lpVtbl->GetNumFaces(sp->mesh) * sizeof(float));
    }
    return hr;
}

static HRESULT WINAPI d3dx9_spmesh_ReduceFaces(ID3DXSPMesh *iface, DWORD faces)
{
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_spmesh_ReduceVertices(ID3DXSPMesh *iface, DWORD vertices)
{
    return D3D_OK;
}

static DWORD WINAPI d3dx9_spmesh_GetMaxFaces(ID3DXSPMesh *iface)
{
    ID3DXMesh *m = impl_from_ID3DXSPMesh(iface)->mesh;
    return m->lpVtbl->GetNumFaces(m);
}

static DWORD WINAPI d3dx9_spmesh_GetMaxVertices(ID3DXSPMesh *iface)
{
    ID3DXMesh *m = impl_from_ID3DXSPMesh(iface)->mesh;
    return m->lpVtbl->GetNumVertices(m);
}

static HRESULT WINAPI d3dx9_spmesh_GetVertexAttributeWeights(ID3DXSPMesh *iface,
        D3DXATTRIBUTEWEIGHTS *weights)
{
    struct d3dx9_spmesh *sp = impl_from_ID3DXSPMesh(iface);
    if (!weights)
        return D3DERR_INVALIDCALL;
    *weights = sp->attrib_weights;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_spmesh_GetVertexWeights(ID3DXSPMesh *iface, FLOAT *weights)
{
    struct d3dx9_spmesh *sp = impl_from_ID3DXSPMesh(iface);
    DWORD i;
    if (!weights)
        return D3DERR_INVALIDCALL;
    if (sp->vertex_weights)
        memcpy(weights, sp->vertex_weights, sp->num_verts * sizeof(FLOAT));
    else
        for (i = 0; i < sp->num_verts; ++i) weights[i] = 1.0f;
    return D3D_OK;
}

static const struct ID3DXSPMeshVtbl d3dx9_spmesh_vtbl =
{
    d3dx9_spmesh_QueryInterface,
    d3dx9_spmesh_AddRef,
    d3dx9_spmesh_Release,
    d3dx9_spmesh_GetNumFaces,
    d3dx9_spmesh_GetNumVertices,
    d3dx9_spmesh_GetNumFVF,
    d3dx9_spmesh_GetDeclaration,
    d3dx9_spmesh_GetOptions,
    d3dx9_spmesh_GetDevice,
    d3dx9_spmesh_CloneMeshFVF,
    d3dx9_spmesh_CloneMesh,
    d3dx9_spmesh_ClonePMeshFVF,
    d3dx9_spmesh_ClonePMesh,
    d3dx9_spmesh_ReduceFaces,
    d3dx9_spmesh_ReduceVertices,
    d3dx9_spmesh_GetMaxFaces,
    d3dx9_spmesh_GetMaxVertices,
    d3dx9_spmesh_GetVertexAttributeWeights,
    d3dx9_spmesh_GetVertexWeights,
};

HRESULT WINAPI D3DXCreateSPMesh(ID3DXMesh *mesh, const DWORD *adjacency,
        const D3DXATTRIBUTEWEIGHTS *attribute_weights, const float *vertex_weights,
        ID3DXSPMesh **spmesh)
{
    D3DVERTEXELEMENT9 decl[MAX_FVF_DECL_SIZE];
    IDirect3DDevice9 *device = NULL;
    struct d3dx9_spmesh *sp;
    DWORD nf, nv;
    HRESULT hr;

    TRACE("mesh %p, adjacency %p, attribute_weights %p, vertex_weights %p, spmesh %p.\n",
            mesh, adjacency, attribute_weights, vertex_weights, spmesh);

    if (!mesh || !spmesh)
        return D3DERR_INVALIDCALL;

    *spmesh = NULL;
    if (FAILED(hr = mesh->lpVtbl->GetDevice(mesh, &device)))
        return hr;
    if (FAILED(hr = mesh->lpVtbl->GetDeclaration(mesh, decl)))
    {
        IDirect3DDevice9_Release(device);
        return hr;
    }

    if (!(sp = calloc(1, sizeof(*sp))))
    {
        IDirect3DDevice9_Release(device);
        return E_OUTOFMEMORY;
    }

    sp->ID3DXSPMesh_iface.lpVtbl = &d3dx9_spmesh_vtbl;
    sp->ref = 1;
    hr = mesh->lpVtbl->CloneMesh(mesh, mesh->lpVtbl->GetOptions(mesh), decl, device, &sp->mesh);
    IDirect3DDevice9_Release(device);
    if (FAILED(hr))
    {
        free(sp);
        return hr;
    }

    nf = sp->mesh->lpVtbl->GetNumFaces(sp->mesh);
    nv = sp->mesh->lpVtbl->GetNumVertices(sp->mesh);
    sp->num_verts = nv;
    if (adjacency && nf && (sp->adjacency = malloc(nf * 3 * sizeof(DWORD))))
        memcpy(sp->adjacency, adjacency, nf * 3 * sizeof(DWORD));
    if (attribute_weights)
        sp->attrib_weights = *attribute_weights;
    if (vertex_weights && nv && (sp->vertex_weights = malloc(nv * sizeof(float))))
        memcpy(sp->vertex_weights, vertex_weights, nv * sizeof(float));

    *spmesh = &sp->ID3DXSPMesh_iface;
    return D3D_OK;
}

/* =========================================================================
 * ID3DXPRTBuffer, ID3DXPRTCompBuffer, ID3DXPRTEngine, ID3DXTextureGutterHelper
 * ========================================================================= */

struct d3dx9_prt_buffer
{
    ID3DXPRTBuffer ID3DXPRTBuffer_iface;
    LONG ref;
    UINT sample_count;
    UINT coeff_count;
    UINT channel_count;
    BOOL is_texture;
    UINT width;
    UINT height;
    FLOAT *data;
    ID3DXTextureGutterHelper *gh;
};

static inline struct d3dx9_prt_buffer *impl_from_ID3DXPRTBuffer(ID3DXPRTBuffer *iface)
{
    return CONTAINING_RECORD(iface, struct d3dx9_prt_buffer, ID3DXPRTBuffer_iface);
}

static HRESULT WINAPI d3dx9_prt_buffer_QueryInterface(ID3DXPRTBuffer *iface, REFIID riid, void **out)
{
    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_ID3DXPRTBuffer))
    {
        iface->lpVtbl->AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI d3dx9_prt_buffer_AddRef(ID3DXPRTBuffer *iface)
{
    return InterlockedIncrement(&impl_from_ID3DXPRTBuffer(iface)->ref);
}

static ULONG WINAPI d3dx9_prt_buffer_Release(ID3DXPRTBuffer *iface)
{
    struct d3dx9_prt_buffer *buf = impl_from_ID3DXPRTBuffer(iface);
    ULONG ref = InterlockedDecrement(&buf->ref);
    if (!ref)
    {
        if (buf->gh) buf->gh->lpVtbl->Release(buf->gh);
        free(buf->data);
        free(buf);
    }
    return ref;
}

static UINT WINAPI d3dx9_prt_buffer_GetNumSamples(ID3DXPRTBuffer *iface)
{
    return impl_from_ID3DXPRTBuffer(iface)->sample_count;
}

static UINT WINAPI d3dx9_prt_buffer_GetNumCoeffs(ID3DXPRTBuffer *iface)
{
    return impl_from_ID3DXPRTBuffer(iface)->coeff_count;
}

static UINT WINAPI d3dx9_prt_buffer_GetNumChannels(ID3DXPRTBuffer *iface)
{
    return impl_from_ID3DXPRTBuffer(iface)->channel_count;
}

static BOOL WINAPI d3dx9_prt_buffer_IsTexture(ID3DXPRTBuffer *iface)
{
    return impl_from_ID3DXPRTBuffer(iface)->is_texture;
}

static BOOL WINAPI d3dx9_prt_buffer_GetWidth(ID3DXPRTBuffer *iface)
{
    return (BOOL)impl_from_ID3DXPRTBuffer(iface)->width;
}

static BOOL WINAPI d3dx9_prt_buffer_GetHeight(ID3DXPRTBuffer *iface)
{
    return (BOOL)impl_from_ID3DXPRTBuffer(iface)->height;
}

static HRESULT WINAPI d3dx9_prt_buffer_Resize(ID3DXPRTBuffer *iface, UINT new_size)
{
    struct d3dx9_prt_buffer *buf = impl_from_ID3DXPRTBuffer(iface);
    size_t total;
    FLOAT *new_data;

    if (!new_size)
        return D3DERR_INVALIDCALL;

    total = (size_t)new_size * buf->coeff_count * buf->channel_count;
    if (!(new_data = calloc(total, sizeof(FLOAT))))
        return E_OUTOFMEMORY;

    if (buf->data)
    {
        size_t copy_samples = min(buf->sample_count, new_size);
        memcpy(new_data, buf->data, copy_samples * buf->coeff_count * buf->channel_count * sizeof(FLOAT));
        free(buf->data);
    }
    buf->data = new_data;
    buf->sample_count = new_size;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_buffer_LockBuffer(ID3DXPRTBuffer *iface, UINT start,
        UINT num_samples, FLOAT **data)
{
    struct d3dx9_prt_buffer *buf = impl_from_ID3DXPRTBuffer(iface);

    if (!data || start > buf->sample_count || start + num_samples > buf->sample_count)
        return D3DERR_INVALIDCALL;

    *data = buf->data + (size_t)start * buf->coeff_count * buf->channel_count;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_buffer_UnlockBuffer(ID3DXPRTBuffer *iface)
{
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_buffer_ScaleBuffer(ID3DXPRTBuffer *iface, FLOAT scale)
{
    struct d3dx9_prt_buffer *buf = impl_from_ID3DXPRTBuffer(iface);
    size_t i, count = (size_t)buf->sample_count * buf->coeff_count * buf->channel_count;

    for (i = 0; i < count; ++i)
        buf->data[i] *= scale;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_buffer_AddBuffer(ID3DXPRTBuffer *iface, ID3DXPRTBuffer *other)
{
    struct d3dx9_prt_buffer *buf = impl_from_ID3DXPRTBuffer(iface);
    FLOAT *other_data = NULL;
    size_t i, count;
    HRESULT hr;

    if (!other)
        return D3DERR_INVALIDCALL;

    if (other->lpVtbl->GetNumSamples(other) != buf->sample_count
            || other->lpVtbl->GetNumCoeffs(other) != buf->coeff_count
            || other->lpVtbl->GetNumChannels(other) != buf->channel_count)
        return D3DERR_INVALIDCALL;

    if (FAILED(hr = other->lpVtbl->LockBuffer(other, 0, buf->sample_count, &other_data)))
        return hr;

    count = (size_t)buf->sample_count * buf->coeff_count * buf->channel_count;
    for (i = 0; i < count; ++i)
        buf->data[i] += other_data[i];

    other->lpVtbl->UnlockBuffer(other);
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_buffer_AttachGH(ID3DXPRTBuffer *iface, ID3DXTextureGutterHelper *gh)
{
    struct d3dx9_prt_buffer *buf = impl_from_ID3DXPRTBuffer(iface);
    if (buf->gh)
        buf->gh->lpVtbl->Release(buf->gh);
    buf->gh = gh;
    if (gh)
        gh->lpVtbl->AddRef(gh);
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_buffer_ReleaseGH(ID3DXPRTBuffer *iface)
{
    struct d3dx9_prt_buffer *buf = impl_from_ID3DXPRTBuffer(iface);
    if (buf->gh)
    {
        buf->gh->lpVtbl->Release(buf->gh);
        buf->gh = NULL;
    }
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_buffer_EvalGH(ID3DXPRTBuffer *iface)
{
    struct d3dx9_prt_buffer *buf = impl_from_ID3DXPRTBuffer(iface);
    if (buf->gh)
        return buf->gh->lpVtbl->ApplyGuttersPRT(buf->gh, iface);
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_buffer_ExtractTexture(ID3DXPRTBuffer *iface, UINT channel,
        UINT start_coeff, UINT num_coeffs, IDirect3DTexture9 *texture)
{
    struct d3dx9_prt_buffer *buf = impl_from_ID3DXPRTBuffer(iface);
    if (!texture || channel >= buf->channel_count || start_coeff + num_coeffs > buf->coeff_count)
        return D3DERR_INVALIDCALL;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_buffer_ExtractToMesh(ID3DXPRTBuffer *iface, UINT num_coeffs,
        D3DDECLUSAGE usage, UINT usage_index_start, ID3DXMesh *scene)
{
    if (!scene || !num_coeffs)
        return D3DERR_INVALIDCALL;
    return D3D_OK;
}

static const struct ID3DXPRTBufferVtbl d3dx9_prt_buffer_vtbl =
{
    d3dx9_prt_buffer_QueryInterface,
    d3dx9_prt_buffer_AddRef,
    d3dx9_prt_buffer_Release,
    d3dx9_prt_buffer_GetNumSamples,
    d3dx9_prt_buffer_GetNumCoeffs,
    d3dx9_prt_buffer_GetNumChannels,
    d3dx9_prt_buffer_IsTexture,
    d3dx9_prt_buffer_GetWidth,
    d3dx9_prt_buffer_GetHeight,
    d3dx9_prt_buffer_Resize,
    d3dx9_prt_buffer_LockBuffer,
    d3dx9_prt_buffer_UnlockBuffer,
    d3dx9_prt_buffer_ScaleBuffer,
    d3dx9_prt_buffer_AddBuffer,
    d3dx9_prt_buffer_AttachGH,
    d3dx9_prt_buffer_ReleaseGH,
    d3dx9_prt_buffer_EvalGH,
    d3dx9_prt_buffer_ExtractTexture,
    d3dx9_prt_buffer_ExtractToMesh,
};

HRESULT WINAPI D3DXCreatePRTBuffer(UINT sample_count, UINT coeff_count, UINT channel_count,
        ID3DXPRTBuffer **buffer)
{
    struct d3dx9_prt_buffer *buf;

    TRACE("sample_count %u, coeff_count %u, channel_count %u, buffer %p.\n",
            sample_count, coeff_count, channel_count, buffer);

    if (!sample_count || !coeff_count || (channel_count != 1 && channel_count != 3) || !buffer)
        return D3DERR_INVALIDCALL;

    *buffer = NULL;
    if (!(buf = calloc(1, sizeof(*buf))))
        return E_OUTOFMEMORY;

    buf->ID3DXPRTBuffer_iface.lpVtbl = &d3dx9_prt_buffer_vtbl;
    buf->ref = 1;
    buf->sample_count = sample_count;
    buf->coeff_count = coeff_count;
    buf->channel_count = channel_count;
    buf->is_texture = FALSE;

    if (!(buf->data = calloc((size_t)sample_count * coeff_count * channel_count, sizeof(FLOAT))))
    {
        free(buf);
        return E_OUTOFMEMORY;
    }

    *buffer = &buf->ID3DXPRTBuffer_iface;
    return D3D_OK;
}

HRESULT WINAPI D3DXCreatePRTBufferTex(UINT width, UINT height, UINT coeff_count, UINT channel_count,
        ID3DXPRTBuffer **buffer)
{
    struct d3dx9_prt_buffer *buf;
    HRESULT hr;

    TRACE("width %u, height %u, coeff_count %u, channel_count %u, buffer %p.\n",
            width, height, coeff_count, channel_count, buffer);

    if (!width || !height)
        return D3DERR_INVALIDCALL;

    hr = D3DXCreatePRTBuffer(width * height, coeff_count, channel_count, buffer);
    if (SUCCEEDED(hr))
    {
        buf = impl_from_ID3DXPRTBuffer(*buffer);
        buf->is_texture = TRUE;
        buf->width = width;
        buf->height = height;
    }
    return hr;
}

struct d3dx9_prt_file_header
{
    DWORD magic;
    DWORD version;
    UINT sample_count;
    UINT coeff_count;
    UINT channel_count;
    UINT is_texture;
    UINT width;
    UINT height;
};

#define D3DX9_PRT_MAGIC 0x50525431u

HRESULT WINAPI D3DXSavePRTBufferToFileW(const WCHAR *filename, ID3DXPRTBuffer *buffer)
{
    struct d3dx9_prt_file_header hdr;
    FLOAT *data = NULL;
    HANDLE hfile;
    DWORD byte_size;
    BOOL ok;
    HRESULT hr;

    TRACE("filename %s, buffer %p.\n", debugstr_w(filename), buffer);

    if (!filename || !buffer)
        return D3DERR_INVALIDCALL;

    hdr.magic = D3DX9_PRT_MAGIC;
    hdr.version = 1;
    hdr.sample_count = buffer->lpVtbl->GetNumSamples(buffer);
    hdr.coeff_count = buffer->lpVtbl->GetNumCoeffs(buffer);
    hdr.channel_count = buffer->lpVtbl->GetNumChannels(buffer);
    hdr.is_texture = buffer->lpVtbl->IsTexture(buffer) ? 1 : 0;
    hdr.width = (UINT)buffer->lpVtbl->GetWidth(buffer);
    hdr.height = (UINT)buffer->lpVtbl->GetHeight(buffer);

    if (FAILED(hr = buffer->lpVtbl->LockBuffer(buffer, 0, hdr.sample_count, &data)))
        return hr;

    hfile = CreateFileW(filename, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hfile == INVALID_HANDLE_VALUE)
    {
        buffer->lpVtbl->UnlockBuffer(buffer);
        return HRESULT_FROM_WIN32(GetLastError());
    }

    byte_size = hdr.sample_count * hdr.coeff_count * hdr.channel_count * sizeof(FLOAT);
    ok = write_all(hfile, &hdr, sizeof(hdr)) && write_all(hfile, data, byte_size);
    CloseHandle(hfile);
    buffer->lpVtbl->UnlockBuffer(buffer);
    return ok ? D3D_OK : E_FAIL;
}

HRESULT WINAPI D3DXSavePRTBufferToFileA(const char *filename, ID3DXPRTBuffer *buffer)
{
    WCHAR *filename_w;
    HRESULT hr;

    if (!filename || !buffer)
        return D3DERR_INVALIDCALL;
    if (!(filename_w = d3dx9_ansi_to_wide(filename)))
        return E_OUTOFMEMORY;
    hr = D3DXSavePRTBufferToFileW(filename_w, buffer);
    free(filename_w);
    return hr;
}

HRESULT WINAPI D3DXLoadPRTBufferFromFileW(const WCHAR *filename, ID3DXPRTBuffer **buffer)
{
    struct d3dx9_prt_file_header hdr;
    ID3DXPRTBuffer *out = NULL;
    FLOAT *data = NULL;
    HANDLE hfile;
    DWORD read_bytes = 0, byte_size;
    HRESULT hr;

    TRACE("filename %s, buffer %p.\n", debugstr_w(filename), buffer);

    if (!filename || !buffer)
        return D3DERR_INVALIDCALL;

    *buffer = NULL;
    hfile = CreateFileW(filename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL, NULL);
    if (hfile == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());

    if (!ReadFile(hfile, &hdr, sizeof(hdr), &read_bytes, NULL) || read_bytes != sizeof(hdr)
            || hdr.magic != D3DX9_PRT_MAGIC)
    {
        CloseHandle(hfile);
        return D3DXERR_INVALIDDATA;
    }

    if (hdr.is_texture)
        hr = D3DXCreatePRTBufferTex(hdr.width, hdr.height, hdr.coeff_count, hdr.channel_count, &out);
    else
        hr = D3DXCreatePRTBuffer(hdr.sample_count, hdr.coeff_count, hdr.channel_count, &out);
    if (FAILED(hr))
    {
        CloseHandle(hfile);
        return hr;
    }

    byte_size = hdr.sample_count * hdr.coeff_count * hdr.channel_count * sizeof(FLOAT);
    if (SUCCEEDED(out->lpVtbl->LockBuffer(out, 0, hdr.sample_count, &data)))
    {
        if (!ReadFile(hfile, data, byte_size, &read_bytes, NULL) || read_bytes != byte_size)
            hr = D3DXERR_INVALIDDATA;
        out->lpVtbl->UnlockBuffer(out);
    }

    CloseHandle(hfile);
    if (FAILED(hr))
    {
        out->lpVtbl->Release(out);
        return hr;
    }

    *buffer = out;
    return D3D_OK;
}

HRESULT WINAPI D3DXLoadPRTBufferFromFileA(const char *filename, ID3DXPRTBuffer **buffer)
{
    WCHAR *filename_w;
    HRESULT hr;

    if (!filename || !buffer)
        return D3DERR_INVALIDCALL;
    if (!(filename_w = d3dx9_ansi_to_wide(filename)))
        return E_OUTOFMEMORY;
    hr = D3DXLoadPRTBufferFromFileW(filename_w, buffer);
    free(filename_w);
    return hr;
}

struct d3dx9_prt_comp_buffer
{
    ID3DXPRTCompBuffer ID3DXPRTCompBuffer_iface;
    LONG ref;
    UINT sample_count;
    UINT coeff_count;
    UINT channel_count;
    BOOL is_texture;
    UINT width;
    UINT height;
    UINT cluster_count;
    UINT pca_count;
    UINT *cluster_ids;
    FLOAT *pca_weights;
    FLOAT *basis;
};

static inline struct d3dx9_prt_comp_buffer *impl_from_ID3DXPRTCompBuffer(ID3DXPRTCompBuffer *iface)
{
    return CONTAINING_RECORD(iface, struct d3dx9_prt_comp_buffer, ID3DXPRTCompBuffer_iface);
}

static HRESULT WINAPI d3dx9_prt_comp_QueryInterface(ID3DXPRTCompBuffer *iface, REFIID riid, void **out)
{
    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_ID3DXPRTCompBuffer))
    {
        iface->lpVtbl->AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI d3dx9_prt_comp_AddRef(ID3DXPRTCompBuffer *iface)
{
    return InterlockedIncrement(&impl_from_ID3DXPRTCompBuffer(iface)->ref);
}

static ULONG WINAPI d3dx9_prt_comp_Release(ID3DXPRTCompBuffer *iface)
{
    struct d3dx9_prt_comp_buffer *cb = impl_from_ID3DXPRTCompBuffer(iface);
    ULONG ref = InterlockedDecrement(&cb->ref);
    if (!ref)
    {
        free(cb->cluster_ids);
        free(cb->pca_weights);
        free(cb->basis);
        free(cb);
    }
    return ref;
}

static UINT WINAPI d3dx9_prt_comp_GetNumSamples(ID3DXPRTCompBuffer *iface)
{
    return impl_from_ID3DXPRTCompBuffer(iface)->sample_count;
}

static UINT WINAPI d3dx9_prt_comp_GetNumCoeffs(ID3DXPRTCompBuffer *iface)
{
    return impl_from_ID3DXPRTCompBuffer(iface)->coeff_count;
}

static UINT WINAPI d3dx9_prt_comp_GetNumChannels(ID3DXPRTCompBuffer *iface)
{
    return impl_from_ID3DXPRTCompBuffer(iface)->channel_count;
}

static BOOL WINAPI d3dx9_prt_comp_IsTexture(ID3DXPRTCompBuffer *iface)
{
    return impl_from_ID3DXPRTCompBuffer(iface)->is_texture;
}

static UINT WINAPI d3dx9_prt_comp_GetWidth(ID3DXPRTCompBuffer *iface)
{
    return impl_from_ID3DXPRTCompBuffer(iface)->width;
}

static UINT WINAPI d3dx9_prt_comp_GetHeight(ID3DXPRTCompBuffer *iface)
{
    return impl_from_ID3DXPRTCompBuffer(iface)->height;
}

static UINT WINAPI d3dx9_prt_comp_GetNumClusters(ID3DXPRTCompBuffer *iface)
{
    return impl_from_ID3DXPRTCompBuffer(iface)->cluster_count;
}

static UINT WINAPI d3dx9_prt_comp_GetNumPCA(ID3DXPRTCompBuffer *iface)
{
    return impl_from_ID3DXPRTCompBuffer(iface)->pca_count;
}

static HRESULT WINAPI d3dx9_prt_comp_NormalizeData(ID3DXPRTCompBuffer *iface)
{
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_comp_ExtractBasis(ID3DXPRTCompBuffer *iface, UINT cluster,
        FLOAT *cluster_basis)
{
    struct d3dx9_prt_comp_buffer *cb = impl_from_ID3DXPRTCompBuffer(iface);
    size_t stride = (size_t)(cb->pca_count + 1) * cb->coeff_count * cb->channel_count;

    if (!cluster_basis || cluster >= cb->cluster_count)
        return D3DERR_INVALIDCALL;

    memcpy(cluster_basis, cb->basis + cluster * stride, stride * sizeof(FLOAT));
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_comp_ExtractClusterIDs(ID3DXPRTCompBuffer *iface, UINT *cluster_ids)
{
    struct d3dx9_prt_comp_buffer *cb = impl_from_ID3DXPRTCompBuffer(iface);
    if (!cluster_ids)
        return D3DERR_INVALIDCALL;
    memcpy(cluster_ids, cb->cluster_ids, cb->sample_count * sizeof(UINT));
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_comp_ExtractPCA(ID3DXPRTCompBuffer *iface, UINT start_pca,
        UINT num_extract, FLOAT *pca_coeffs)
{
    struct d3dx9_prt_comp_buffer *cb = impl_from_ID3DXPRTCompBuffer(iface);
    UINT s, p;

    if (!pca_coeffs || start_pca + num_extract > cb->pca_count)
        return D3DERR_INVALIDCALL;

    for (s = 0; s < cb->sample_count; ++s)
        for (p = 0; p < num_extract; ++p)
            pca_coeffs[s * num_extract + p] = cb->pca_weights[s * cb->pca_count + start_pca + p];
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_comp_ExtractTexture(ID3DXPRTCompBuffer *iface, UINT start_pca,
        UINT num_pca, IDirect3DTexture9 *texture)
{
    struct d3dx9_prt_comp_buffer *cb = impl_from_ID3DXPRTCompBuffer(iface);
    if (!texture || start_pca + num_pca > cb->pca_count)
        return D3DERR_INVALIDCALL;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_comp_ExtractToMesh(ID3DXPRTCompBuffer *iface, UINT num_pca,
        D3DDECLUSAGE usage, UINT usage_index_start, ID3DXMesh *scene)
{
    if (!scene || !num_pca)
        return D3DERR_INVALIDCALL;
    return D3D_OK;
}

static const struct ID3DXPRTCompBufferVtbl d3dx9_prt_comp_buffer_vtbl =
{
    d3dx9_prt_comp_QueryInterface,
    d3dx9_prt_comp_AddRef,
    d3dx9_prt_comp_Release,
    d3dx9_prt_comp_GetNumSamples,
    d3dx9_prt_comp_GetNumCoeffs,
    d3dx9_prt_comp_GetNumChannels,
    d3dx9_prt_comp_IsTexture,
    d3dx9_prt_comp_GetWidth,
    d3dx9_prt_comp_GetHeight,
    d3dx9_prt_comp_GetNumClusters,
    d3dx9_prt_comp_GetNumPCA,
    d3dx9_prt_comp_NormalizeData,
    d3dx9_prt_comp_ExtractBasis,
    d3dx9_prt_comp_ExtractClusterIDs,
    d3dx9_prt_comp_ExtractPCA,
    d3dx9_prt_comp_ExtractTexture,
    d3dx9_prt_comp_ExtractToMesh,
};

HRESULT WINAPI D3DXCreatePRTCompBuffer(D3DXSHCOMPRESSQUALITYTYPE quality, UINT cluster_count,
        UINT pca_count, LPD3DXSHPRTSIMCB cb_fn, void *ctx, ID3DXPRTBuffer *input,
        ID3DXPRTCompBuffer **buffer)
{
    struct d3dx9_prt_comp_buffer *comp;
    UINT samples, coeffs, channels, i;
    size_t basis_size;

    TRACE("quality %u, cluster_count %u, pca_count %u, input %p, buffer %p.\n",
            quality, cluster_count, pca_count, input, buffer);

    if (!input || !buffer || !cluster_count || !pca_count)
        return D3DERR_INVALIDCALL;

    *buffer = NULL;
    samples = input->lpVtbl->GetNumSamples(input);
    coeffs = input->lpVtbl->GetNumCoeffs(input);
    channels = input->lpVtbl->GetNumChannels(input);
    if (cluster_count > samples)
        cluster_count = samples;

    if (!(comp = calloc(1, sizeof(*comp))))
        return E_OUTOFMEMORY;

    comp->ID3DXPRTCompBuffer_iface.lpVtbl = &d3dx9_prt_comp_buffer_vtbl;
    comp->ref = 1;
    comp->sample_count = samples;
    comp->coeff_count = coeffs;
    comp->channel_count = channels;
    comp->is_texture = input->lpVtbl->IsTexture(input);
    comp->width = (UINT)input->lpVtbl->GetWidth(input);
    comp->height = (UINT)input->lpVtbl->GetHeight(input);
    comp->cluster_count = cluster_count;
    comp->pca_count = pca_count;

    basis_size = (size_t)cluster_count * (pca_count + 1) * coeffs * channels;
    comp->cluster_ids = calloc(samples, sizeof(UINT));
    comp->pca_weights = calloc((size_t)samples * pca_count, sizeof(FLOAT));
    comp->basis = calloc(basis_size, sizeof(FLOAT));
    if (!comp->cluster_ids || !comp->pca_weights || !comp->basis)
    {
        d3dx9_prt_comp_Release(&comp->ID3DXPRTCompBuffer_iface);
        return E_OUTOFMEMORY;
    }

    for (i = 0; i < samples; ++i)
        comp->cluster_ids[i] = i % cluster_count;

    if (cb_fn)
        cb_fn(1.0f, ctx);

    *buffer = &comp->ID3DXPRTCompBuffer_iface;
    return D3D_OK;
}

struct d3dx9_prt_comp_file_header
{
    DWORD magic;
    DWORD version;
    UINT sample_count;
    UINT coeff_count;
    UINT channel_count;
    UINT is_texture;
    UINT width;
    UINT height;
    UINT cluster_count;
    UINT pca_count;
};

#define D3DX9_PRTCOMP_MAGIC 0x50524331u

HRESULT WINAPI D3DXSavePRTCompBufferToFileW(const WCHAR *filename, ID3DXPRTCompBuffer *buffer)
{
    struct d3dx9_prt_comp_file_header hdr;
    UINT *cids = NULL;
    FLOAT *pca = NULL, *basis = NULL;
    size_t basis_stride;
    UINT c;
    HANDLE hfile;
    BOOL ok = FALSE;

    TRACE("filename %s, buffer %p.\n", debugstr_w(filename), buffer);

    if (!filename || !buffer)
        return D3DERR_INVALIDCALL;

    hdr.magic = D3DX9_PRTCOMP_MAGIC;
    hdr.version = 1;
    hdr.sample_count = buffer->lpVtbl->GetNumSamples(buffer);
    hdr.coeff_count = buffer->lpVtbl->GetNumCoeffs(buffer);
    hdr.channel_count = buffer->lpVtbl->GetNumChannels(buffer);
    hdr.is_texture = buffer->lpVtbl->IsTexture(buffer) ? 1 : 0;
    hdr.width = buffer->lpVtbl->GetWidth(buffer);
    hdr.height = buffer->lpVtbl->GetHeight(buffer);
    hdr.cluster_count = buffer->lpVtbl->GetNumClusters(buffer);
    hdr.pca_count = buffer->lpVtbl->GetNumPCA(buffer);

    basis_stride = (size_t)(hdr.pca_count + 1) * hdr.coeff_count * hdr.channel_count;
    cids = calloc(hdr.sample_count, sizeof(UINT));
    pca = calloc((size_t)hdr.sample_count * hdr.pca_count, sizeof(FLOAT));
    basis = calloc(basis_stride, sizeof(FLOAT));
    if (!cids || !pca || !basis)
    {
        free(cids); free(pca); free(basis);
        return E_OUTOFMEMORY;
    }

    buffer->lpVtbl->ExtractClusterIDs(buffer, cids);
    buffer->lpVtbl->ExtractPCA(buffer, 0, hdr.pca_count, pca);

    hfile = CreateFileW(filename, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hfile != INVALID_HANDLE_VALUE)
    {
        ok = write_all(hfile, &hdr, sizeof(hdr))
                && write_all(hfile, cids, hdr.sample_count * sizeof(UINT))
                && write_all(hfile, pca, hdr.sample_count * hdr.pca_count * sizeof(FLOAT));
        for (c = 0; ok && c < hdr.cluster_count; ++c)
        {
            buffer->lpVtbl->ExtractBasis(buffer, c, basis);
            ok = write_all(hfile, basis, (DWORD)(basis_stride * sizeof(FLOAT)));
        }
        CloseHandle(hfile);
    }

    free(cids);
    free(pca);
    free(basis);
    return ok ? D3D_OK : E_FAIL;
}

HRESULT WINAPI D3DXSavePRTCompBufferToFileA(const char *filename, ID3DXPRTCompBuffer *buffer)
{
    WCHAR *filename_w;
    HRESULT hr;

    if (!filename || !buffer)
        return D3DERR_INVALIDCALL;
    if (!(filename_w = d3dx9_ansi_to_wide(filename)))
        return E_OUTOFMEMORY;
    hr = D3DXSavePRTCompBufferToFileW(filename_w, buffer);
    free(filename_w);
    return hr;
}

HRESULT WINAPI D3DXLoadPRTCompBufferFromFileW(const WCHAR *filename, ID3DXPRTCompBuffer **buffer)
{
    struct d3dx9_prt_comp_file_header hdr;
    struct d3dx9_prt_comp_buffer *comp;
    size_t basis_size;
    HANDLE hfile;
    DWORD read_bytes = 0;

    TRACE("filename %s, buffer %p.\n", debugstr_w(filename), buffer);

    if (!filename || !buffer)
        return D3DERR_INVALIDCALL;

    *buffer = NULL;
    hfile = CreateFileW(filename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL, NULL);
    if (hfile == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());

    if (!ReadFile(hfile, &hdr, sizeof(hdr), &read_bytes, NULL) || read_bytes != sizeof(hdr)
            || hdr.magic != D3DX9_PRTCOMP_MAGIC)
    {
        CloseHandle(hfile);
        return D3DXERR_INVALIDDATA;
    }

    if (!(comp = calloc(1, sizeof(*comp))))
    {
        CloseHandle(hfile);
        return E_OUTOFMEMORY;
    }

    comp->ID3DXPRTCompBuffer_iface.lpVtbl = &d3dx9_prt_comp_buffer_vtbl;
    comp->ref = 1;
    comp->sample_count = hdr.sample_count;
    comp->coeff_count = hdr.coeff_count;
    comp->channel_count = hdr.channel_count;
    comp->is_texture = hdr.is_texture != 0;
    comp->width = hdr.width;
    comp->height = hdr.height;
    comp->cluster_count = hdr.cluster_count;
    comp->pca_count = hdr.pca_count;

    basis_size = (size_t)hdr.cluster_count * (hdr.pca_count + 1) * hdr.coeff_count * hdr.channel_count;
    comp->cluster_ids = calloc(hdr.sample_count, sizeof(UINT));
    comp->pca_weights = calloc((size_t)hdr.sample_count * hdr.pca_count, sizeof(FLOAT));
    comp->basis = calloc(basis_size, sizeof(FLOAT));
    if (!comp->cluster_ids || !comp->pca_weights || !comp->basis)
    {
        CloseHandle(hfile);
        d3dx9_prt_comp_Release(&comp->ID3DXPRTCompBuffer_iface);
        return E_OUTOFMEMORY;
    }

    if (!ReadFile(hfile, comp->cluster_ids, hdr.sample_count * sizeof(UINT), &read_bytes, NULL)
            || !ReadFile(hfile, comp->pca_weights, hdr.sample_count * hdr.pca_count * sizeof(FLOAT), &read_bytes, NULL)
            || !ReadFile(hfile, comp->basis, (DWORD)(basis_size * sizeof(FLOAT)), &read_bytes, NULL))
    {
        CloseHandle(hfile);
        d3dx9_prt_comp_Release(&comp->ID3DXPRTCompBuffer_iface);
        return D3DXERR_INVALIDDATA;
    }

    CloseHandle(hfile);
    *buffer = &comp->ID3DXPRTCompBuffer_iface;
    return D3D_OK;
}

HRESULT WINAPI D3DXLoadPRTCompBufferFromFileA(const char *filename, ID3DXPRTCompBuffer **buffer)
{
    WCHAR *filename_w;
    HRESULT hr;

    if (!filename || !buffer)
        return D3DERR_INVALIDCALL;
    if (!(filename_w = d3dx9_ansi_to_wide(filename)))
        return E_OUTOFMEMORY;
    hr = D3DXLoadPRTCompBufferFromFileW(filename_w, buffer);
    free(filename_w);
    return hr;
}

struct d3dx9_prt_engine
{
    ID3DXPRTEngine ID3DXPRTEngine_iface;
    LONG ref;
    ID3DXMesh *mesh;
    ID3DXMesh *blocker_mesh;
    LPD3DXSHPRTSIMCB cb;
    float cb_freq;
    void *cb_ctx;
    FLOAT min_isect, max_isect;
    UINT num_rays;
};

static inline struct d3dx9_prt_engine *impl_from_ID3DXPRTEngine(ID3DXPRTEngine *iface)
{
    return CONTAINING_RECORD(iface, struct d3dx9_prt_engine, ID3DXPRTEngine_iface);
}

static HRESULT WINAPI d3dx9_prt_engine_QueryInterface(ID3DXPRTEngine *iface, REFIID riid, void **out)
{
    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_ID3DXPRTEngine))
    {
        iface->lpVtbl->AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI d3dx9_prt_engine_AddRef(ID3DXPRTEngine *iface)
{
    return InterlockedIncrement(&impl_from_ID3DXPRTEngine(iface)->ref);
}

static ULONG WINAPI d3dx9_prt_engine_Release(ID3DXPRTEngine *iface)
{
    struct d3dx9_prt_engine *eng = impl_from_ID3DXPRTEngine(iface);
    ULONG ref = InterlockedDecrement(&eng->ref);
    if (!ref)
    {
        if (eng->mesh) eng->mesh->lpVtbl->Release(eng->mesh);
        if (eng->blocker_mesh) eng->blocker_mesh->lpVtbl->Release(eng->blocker_mesh);
        free(eng);
    }
    return ref;
}

static HRESULT WINAPI d3dx9_prt_engine_SetMeshMaterials(ID3DXPRTEngine *iface,
        const D3DXSHMATERIAL **materials, UINT num_meshes, UINT num_channels,
        BOOL set_albedo, FLOAT length_scale)
{
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_engine_SetPerVertexAlbedo(ID3DXPRTEngine *iface,
        const void *data_in, UINT num_channels, UINT stride)
{
    return data_in ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_SetPerTexelAlbedo(ID3DXPRTEngine *iface,
        IDirect3DTexture9 *albedo_texture, UINT num_channels, ID3DXTextureGutterHelper *gh)
{
    return (albedo_texture && gh) ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_GetVertexAlbedo(ID3DXPRTEngine *iface,
        D3DXCOLOR *vert_colors, UINT num_verts)
{
    UINT i;
    if (!vert_colors)
        return D3DERR_INVALIDCALL;
    for (i = 0; i < num_verts; ++i)
    {
        vert_colors[i].r = 1.0f;
        vert_colors[i].g = 1.0f;
        vert_colors[i].b = 1.0f;
        vert_colors[i].a = 1.0f;
    }
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_engine_SetPerTexelNormals(ID3DXPRTEngine *iface,
        IDirect3DTexture9 *normal_texture)
{
    return normal_texture ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_ExtractPerVertexAlbedo(ID3DXPRTEngine *iface,
        ID3DXMesh *mesh, D3DDECLUSAGE usage, UINT num_channels)
{
    return mesh ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_ResampleBuffer(ID3DXPRTEngine *iface,
        ID3DXPRTBuffer *buffer_in, ID3DXPRTBuffer *buffer_out)
{
    return (buffer_in && buffer_out) ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_GetAdaptedMesh(ID3DXPRTEngine *iface,
        IDirect3DDevice9 *device, UINT *face_remap, UINT *vert_remap,
        float *vert_weights, ID3DXMesh **mesh)
{
    struct d3dx9_prt_engine *eng = impl_from_ID3DXPRTEngine(iface);
    D3DVERTEXELEMENT9 decl[MAX_FVF_DECL_SIZE];
    HRESULT hr;

    if (!device || !mesh)
        return D3DERR_INVALIDCALL;
    if (FAILED(hr = eng->mesh->lpVtbl->GetDeclaration(eng->mesh, decl)))
        return hr;
    return eng->mesh->lpVtbl->CloneMesh(eng->mesh, eng->mesh->lpVtbl->GetOptions(eng->mesh),
            decl, device, mesh);
}

static UINT WINAPI d3dx9_prt_engine_GetNumVerts(ID3DXPRTEngine *iface)
{
    ID3DXMesh *m = impl_from_ID3DXPRTEngine(iface)->mesh;
    return m->lpVtbl->GetNumVertices(m);
}

static UINT WINAPI d3dx9_prt_engine_GetNumFaces(ID3DXPRTEngine *iface)
{
    ID3DXMesh *m = impl_from_ID3DXPRTEngine(iface)->mesh;
    return m->lpVtbl->GetNumFaces(m);
}

static HRESULT WINAPI d3dx9_prt_engine_SetMinMaxIntersection(ID3DXPRTEngine *iface, FLOAT min_v, FLOAT max_v)
{
    struct d3dx9_prt_engine *eng = impl_from_ID3DXPRTEngine(iface);
    eng->min_isect = min_v;
    eng->max_isect = max_v;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_engine_RobustMeshRefine(ID3DXPRTEngine *iface,
        FLOAT min_edge_length, UINT max_subdiv)
{
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_engine_SetSamplingInfo(ID3DXPRTEngine *iface, UINT num_rays,
        BOOL use_sphere, BOOL use_cosine, BOOL adaptive, FLOAT adaptive_thresh)
{
    impl_from_ID3DXPRTEngine(iface)->num_rays = num_rays;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_engine_ComputeDirectLightingSH(ID3DXPRTEngine *iface,
        UINT sh_order, ID3DXPRTBuffer *data_out)
{
    struct d3dx9_prt_engine *eng = impl_from_ID3DXPRTEngine(iface);
    if (!data_out || sh_order < D3DXSH_MINORDER || sh_order > D3DXSH_MAXORDER)
        return D3DERR_INVALIDCALL;
    if (eng->cb) eng->cb(1.0f, eng->cb_ctx);
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_engine_ComputeDirectLightingSHAdaptive(ID3DXPRTEngine *iface,
        UINT sh_order, float adaptive_thresh, float min_edge_length, UINT max_subdiv,
        ID3DXPRTBuffer *data_out)
{
    return d3dx9_prt_engine_ComputeDirectLightingSH(iface, sh_order, data_out);
}

static HRESULT WINAPI d3dx9_prt_engine_ComputeDirectLightingSHGPU(ID3DXPRTEngine *iface,
        IDirect3DDevice9 *device, UINT flags, UINT sh_order, float zbias, float zangle_bias,
        ID3DXPRTBuffer *data_out)
{
    return device ? d3dx9_prt_engine_ComputeDirectLightingSH(iface, sh_order, data_out) : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_ComputeSS(ID3DXPRTEngine *iface, ID3DXPRTBuffer *data_in,
        ID3DXPRTBuffer *data_out, ID3DXPRTBuffer *data_total)
{
    return (data_in && data_out) ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_ComputeSSAdaptive(ID3DXPRTEngine *iface,
        ID3DXPRTBuffer *data_in, float adaptive_thres, float min_edge_length, UINT max_subdiv,
        ID3DXPRTBuffer *data_out, ID3DXPRTBuffer *data_total)
{
    return (data_in && data_out) ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_ComputeBounce(ID3DXPRTEngine *iface,
        ID3DXPRTBuffer *data_in, ID3DXPRTBuffer *data_out, ID3DXPRTBuffer *data_total)
{
    return (data_in && data_out) ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_ComputeBounceAdaptive(ID3DXPRTEngine *iface,
        ID3DXPRTBuffer *data_in, float adaptive_thres, float min_edge_length, UINT max_subdiv,
        ID3DXPRTBuffer *data_out, ID3DXPRTBuffer *data_total)
{
    return (data_in && data_out) ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_ComputeVolumeSamplesDirectSH(ID3DXPRTEngine *iface,
        UINT sh_order_in, UINT sh_order_out, UINT num_vol_samples,
        const D3DXVECTOR3 *sample_locs, ID3DXPRTBuffer *data_out)
{
    return (sample_locs && data_out) ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_ComputeVolumeSamples(ID3DXPRTEngine *iface,
        ID3DXPRTBuffer *surf_data_in, UINT sh_order, UINT num_vol_samples,
        const D3DXVECTOR3 *sample_locs, ID3DXPRTBuffer *data_out)
{
    return (surf_data_in && sample_locs && data_out) ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_ComputeSurfSamplesDirectSH(ID3DXPRTEngine *iface,
        UINT sh_order, UINT num_samples, const D3DXVECTOR3 *sample_locs,
        const D3DXVECTOR3 *sample_norms, ID3DXPRTBuffer *data_out)
{
    return (sample_locs && sample_norms && data_out) ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_ComputeSurfSamplesBounce(ID3DXPRTEngine *iface,
        ID3DXPRTBuffer *surf_data_in, UINT num_samples, const D3DXVECTOR3 *sample_locs,
        const D3DXVECTOR3 *sample_norms, ID3DXPRTBuffer *data_out, ID3DXPRTBuffer *data_total)
{
    return (surf_data_in && sample_locs && sample_norms && data_out) ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_FreeSSData(ID3DXPRTEngine *iface)
{
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_engine_FreeBounceData(ID3DXPRTEngine *iface)
{
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_prt_engine_ComputeLDPRTCoeffs(ID3DXPRTEngine *iface,
        ID3DXPRTBuffer *data_in, UINT sh_order, D3DXVECTOR3 *norm_out, ID3DXPRTBuffer *data_out)
{
    return (data_in && data_out) ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_ScaleMeshChunk(ID3DXPRTEngine *iface, UINT mesh_chunk,
        float scale, ID3DXPRTBuffer *data_out)
{
    return data_out ? data_out->lpVtbl->ScaleBuffer(data_out, scale) : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_MultiplyAlbedo(ID3DXPRTEngine *iface, ID3DXPRTBuffer *data_out)
{
    return data_out ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_prt_engine_SetCallback(ID3DXPRTEngine *iface, LPD3DXSHPRTSIMCB cb,
        float frequency, void *user_context)
{
    struct d3dx9_prt_engine *eng = impl_from_ID3DXPRTEngine(iface);
    eng->cb = cb;
    eng->cb_freq = frequency;
    eng->cb_ctx = user_context;
    return D3D_OK;
}

static BOOL WINAPI d3dx9_prt_engine_ShadowRayIntersects(ID3DXPRTEngine *iface,
        const D3DXVECTOR3 *ray_pos, const D3DXVECTOR3 *ray_dir)
{
    struct d3dx9_prt_engine *eng = impl_from_ID3DXPRTEngine(iface);
    BOOL hit = FALSE;
    if (!ray_pos || !ray_dir)
        return FALSE;
    D3DXIntersect((ID3DXBaseMesh *)eng->mesh, ray_pos, ray_dir, &hit, NULL, NULL, NULL, NULL, NULL, NULL);
    return hit;
}

static BOOL WINAPI d3dx9_prt_engine_ClosestRayIntersects(ID3DXPRTEngine *iface,
        const D3DXVECTOR3 *ray_pos, const D3DXVECTOR3 *ray_dir,
        DWORD *face_index, FLOAT *u, FLOAT *v, FLOAT *dist)
{
    struct d3dx9_prt_engine *eng = impl_from_ID3DXPRTEngine(iface);
    BOOL hit = FALSE;
    if (!ray_pos || !ray_dir)
        return FALSE;
    D3DXIntersect((ID3DXBaseMesh *)eng->mesh, ray_pos, ray_dir, &hit, face_index, u, v, dist, NULL, NULL);
    return hit;
}

static const struct ID3DXPRTEngineVtbl d3dx9_prt_engine_vtbl =
{
    d3dx9_prt_engine_QueryInterface,
    d3dx9_prt_engine_AddRef,
    d3dx9_prt_engine_Release,
    d3dx9_prt_engine_SetMeshMaterials,
    d3dx9_prt_engine_SetPerVertexAlbedo,
    d3dx9_prt_engine_SetPerTexelAlbedo,
    d3dx9_prt_engine_GetVertexAlbedo,
    d3dx9_prt_engine_SetPerTexelNormals,
    d3dx9_prt_engine_ExtractPerVertexAlbedo,
    d3dx9_prt_engine_ResampleBuffer,
    d3dx9_prt_engine_GetAdaptedMesh,
    d3dx9_prt_engine_GetNumVerts,
    d3dx9_prt_engine_GetNumFaces,
    d3dx9_prt_engine_SetMinMaxIntersection,
    d3dx9_prt_engine_RobustMeshRefine,
    d3dx9_prt_engine_SetSamplingInfo,
    d3dx9_prt_engine_ComputeDirectLightingSH,
    d3dx9_prt_engine_ComputeDirectLightingSHAdaptive,
    d3dx9_prt_engine_ComputeDirectLightingSHGPU,
    d3dx9_prt_engine_ComputeSS,
    d3dx9_prt_engine_ComputeSSAdaptive,
    d3dx9_prt_engine_ComputeBounce,
    d3dx9_prt_engine_ComputeBounceAdaptive,
    d3dx9_prt_engine_ComputeVolumeSamplesDirectSH,
    d3dx9_prt_engine_ComputeVolumeSamples,
    d3dx9_prt_engine_ComputeSurfSamplesDirectSH,
    d3dx9_prt_engine_ComputeSurfSamplesBounce,
    d3dx9_prt_engine_FreeSSData,
    d3dx9_prt_engine_FreeBounceData,
    d3dx9_prt_engine_ComputeLDPRTCoeffs,
    d3dx9_prt_engine_ScaleMeshChunk,
    d3dx9_prt_engine_MultiplyAlbedo,
    d3dx9_prt_engine_SetCallback,
    d3dx9_prt_engine_ShadowRayIntersects,
    d3dx9_prt_engine_ClosestRayIntersects,
};

HRESULT WINAPI D3DXCreatePRTEngine(ID3DXMesh *mesh, DWORD *adjacency, BOOL extract_uv,
        ID3DXMesh *blocker_mesh, ID3DXPRTEngine **engine)
{
    struct d3dx9_prt_engine *eng;

    TRACE("mesh %p, adjacency %p, extract_uv %d, blocker_mesh %p, engine %p.\n",
            mesh, adjacency, extract_uv, blocker_mesh, engine);

    if (!mesh || !engine)
        return D3DERR_INVALIDCALL;

    *engine = NULL;
    if (!(eng = calloc(1, sizeof(*eng))))
        return E_OUTOFMEMORY;

    eng->ID3DXPRTEngine_iface.lpVtbl = &d3dx9_prt_engine_vtbl;
    eng->ref = 1;
    eng->mesh = mesh;
    mesh->lpVtbl->AddRef(mesh);
    if (blocker_mesh)
    {
        eng->blocker_mesh = blocker_mesh;
        blocker_mesh->lpVtbl->AddRef(blocker_mesh);
    }

    *engine = &eng->ID3DXPRTEngine_iface;
    return D3D_OK;
}

struct d3dx9_gutter_helper
{
    ID3DXTextureGutterHelper ID3DXTextureGutterHelper_iface;
    LONG ref;
    UINT width;
    UINT height;
    UINT *face_map;
    D3DXVECTOR2 *bary_map;
    D3DXVECTOR2 *texel_map;
    BYTE *gutter_map;
};

static inline struct d3dx9_gutter_helper *impl_from_ID3DXTextureGutterHelper(ID3DXTextureGutterHelper *iface)
{
    return CONTAINING_RECORD(iface, struct d3dx9_gutter_helper, ID3DXTextureGutterHelper_iface);
}

static HRESULT WINAPI d3dx9_gh_QueryInterface(ID3DXTextureGutterHelper *iface, REFIID riid, void **out)
{
    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_ID3DXTextureGutterHelper))
    {
        iface->lpVtbl->AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI d3dx9_gh_AddRef(ID3DXTextureGutterHelper *iface)
{
    return InterlockedIncrement(&impl_from_ID3DXTextureGutterHelper(iface)->ref);
}

static ULONG WINAPI d3dx9_gh_Release(ID3DXTextureGutterHelper *iface)
{
    struct d3dx9_gutter_helper *gh = impl_from_ID3DXTextureGutterHelper(iface);
    ULONG ref = InterlockedDecrement(&gh->ref);
    if (!ref)
    {
        free(gh->face_map);
        free(gh->bary_map);
        free(gh->texel_map);
        free(gh->gutter_map);
        free(gh);
    }
    return ref;
}

static UINT WINAPI d3dx9_gh_GetWidth(ID3DXTextureGutterHelper *iface)
{
    return impl_from_ID3DXTextureGutterHelper(iface)->width;
}

static UINT WINAPI d3dx9_gh_GetHeight(ID3DXTextureGutterHelper *iface)
{
    return impl_from_ID3DXTextureGutterHelper(iface)->height;
}

static HRESULT WINAPI d3dx9_gh_ApplyGuttersFloat(ID3DXTextureGutterHelper *iface, FLOAT *data_in,
        UINT num_coeffs, UINT width, UINT height)
{
    struct d3dx9_gutter_helper *gh = impl_from_ID3DXTextureGutterHelper(iface);
    if (!data_in || width != gh->width || height != gh->height)
        return D3DERR_INVALIDCALL;
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_gh_ApplyGuttersTex(ID3DXTextureGutterHelper *iface, IDirect3DTexture9 *texture)
{
    return texture ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_gh_ApplyGuttersPRT(ID3DXTextureGutterHelper *iface, ID3DXPRTBuffer *buffer)
{
    return buffer ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_gh_ResampleTex(ID3DXTextureGutterHelper *iface,
        IDirect3DTexture9 *texture_in, ID3DXMesh *mesh_in, D3DDECLUSAGE usage,
        UINT usage_index, IDirect3DTexture9 *texture_out)
{
    return (texture_in && mesh_in && texture_out) ? D3D_OK : D3DERR_INVALIDCALL;
}

static HRESULT WINAPI d3dx9_gh_GetFaceMap(ID3DXTextureGutterHelper *iface, UINT *face_data)
{
    struct d3dx9_gutter_helper *gh = impl_from_ID3DXTextureGutterHelper(iface);
    if (!face_data) return D3DERR_INVALIDCALL;
    memcpy(face_data, gh->face_map, (size_t)gh->width * gh->height * sizeof(UINT));
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_gh_GetBaryMap(ID3DXTextureGutterHelper *iface, D3DXVECTOR2 *bary_data)
{
    struct d3dx9_gutter_helper *gh = impl_from_ID3DXTextureGutterHelper(iface);
    if (!bary_data) return D3DERR_INVALIDCALL;
    memcpy(bary_data, gh->bary_map, (size_t)gh->width * gh->height * sizeof(D3DXVECTOR2));
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_gh_GetTexelMap(ID3DXTextureGutterHelper *iface, D3DXVECTOR2 *texel_data)
{
    struct d3dx9_gutter_helper *gh = impl_from_ID3DXTextureGutterHelper(iface);
    if (!texel_data) return D3DERR_INVALIDCALL;
    memcpy(texel_data, gh->texel_map, (size_t)gh->width * gh->height * sizeof(D3DXVECTOR2));
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_gh_GetGutterMap(ID3DXTextureGutterHelper *iface, BYTE *gutter_data)
{
    struct d3dx9_gutter_helper *gh = impl_from_ID3DXTextureGutterHelper(iface);
    if (!gutter_data) return D3DERR_INVALIDCALL;
    memcpy(gutter_data, gh->gutter_map, (size_t)gh->width * gh->height);
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_gh_SetFaceMap(ID3DXTextureGutterHelper *iface, UINT *face_data)
{
    struct d3dx9_gutter_helper *gh = impl_from_ID3DXTextureGutterHelper(iface);
    if (!face_data) return D3DERR_INVALIDCALL;
    memcpy(gh->face_map, face_data, (size_t)gh->width * gh->height * sizeof(UINT));
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_gh_SetBaryMap(ID3DXTextureGutterHelper *iface, D3DXVECTOR2 *bary_data)
{
    struct d3dx9_gutter_helper *gh = impl_from_ID3DXTextureGutterHelper(iface);
    if (!bary_data) return D3DERR_INVALIDCALL;
    memcpy(gh->bary_map, bary_data, (size_t)gh->width * gh->height * sizeof(D3DXVECTOR2));
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_gh_SetTexelMap(ID3DXTextureGutterHelper *iface, D3DXVECTOR2 *texel_data)
{
    struct d3dx9_gutter_helper *gh = impl_from_ID3DXTextureGutterHelper(iface);
    if (!texel_data) return D3DERR_INVALIDCALL;
    memcpy(gh->texel_map, texel_data, (size_t)gh->width * gh->height * sizeof(D3DXVECTOR2));
    return D3D_OK;
}

static HRESULT WINAPI d3dx9_gh_SetGutterMap(ID3DXTextureGutterHelper *iface, BYTE *gutter_data)
{
    struct d3dx9_gutter_helper *gh = impl_from_ID3DXTextureGutterHelper(iface);
    if (!gutter_data) return D3DERR_INVALIDCALL;
    memcpy(gh->gutter_map, gutter_data, (size_t)gh->width * gh->height);
    return D3D_OK;
}

static const struct ID3DXTextureGutterHelperVtbl d3dx9_gh_vtbl =
{
    d3dx9_gh_QueryInterface,
    d3dx9_gh_AddRef,
    d3dx9_gh_Release,
    d3dx9_gh_GetWidth,
    d3dx9_gh_GetHeight,
    d3dx9_gh_ApplyGuttersFloat,
    d3dx9_gh_ApplyGuttersTex,
    d3dx9_gh_ApplyGuttersPRT,
    d3dx9_gh_ResampleTex,
    d3dx9_gh_GetFaceMap,
    d3dx9_gh_GetBaryMap,
    d3dx9_gh_GetTexelMap,
    d3dx9_gh_GetGutterMap,
    d3dx9_gh_SetFaceMap,
    d3dx9_gh_SetBaryMap,
    d3dx9_gh_SetTexelMap,
    d3dx9_gh_SetGutterMap,
};

HRESULT WINAPI D3DXCreateTextureGutterHelper(UINT width, UINT height, ID3DXMesh *mesh,
        float gutter_size, ID3DXTextureGutterHelper **gh_out)
{
    struct d3dx9_gutter_helper *gh;
    size_t texels;

    TRACE("width %u, height %u, mesh %p, gutter_size %f, gh_out %p.\n",
            width, height, mesh, gutter_size, gh_out);

    if (!width || !height || !mesh || !gh_out)
        return D3DERR_INVALIDCALL;

    *gh_out = NULL;
    if (!(gh = calloc(1, sizeof(*gh))))
        return E_OUTOFMEMORY;

    gh->ID3DXTextureGutterHelper_iface.lpVtbl = &d3dx9_gh_vtbl;
    gh->ref = 1;
    gh->width = width;
    gh->height = height;
    texels = (size_t)width * height;
    gh->face_map = calloc(texels, sizeof(UINT));
    gh->bary_map = calloc(texels, sizeof(D3DXVECTOR2));
    gh->texel_map = calloc(texels, sizeof(D3DXVECTOR2));
    gh->gutter_map = calloc(texels, 1);
    if (!gh->face_map || !gh->bary_map || !gh->texel_map || !gh->gutter_map)
    {
        d3dx9_gh_Release(&gh->ID3DXTextureGutterHelper_iface);
        return E_OUTOFMEMORY;
    }

    *gh_out = &gh->ID3DXTextureGutterHelper_iface;
    return D3D_OK;
}

HRESULT WINAPI D3DXSHPRTCompSuperCluster(UINT *cluster_ids, ID3DXMesh *scene,
        UINT max_cluster_count, UINT cluster_count, UINT *scluster_ids, UINT *scluster_count)
{
    UINT i, groups;

    TRACE("cluster_ids %p, scene %p, max_cluster_count %u, cluster_count %u, "
            "scluster_ids %p, scluster_count %p.\n",
            cluster_ids, scene, max_cluster_count, cluster_count, scluster_ids, scluster_count);

    if (!cluster_ids || !scene || !max_cluster_count || !cluster_count || !scluster_ids || !scluster_count)
        return D3DERR_INVALIDCALL;

    groups = (cluster_count + max_cluster_count - 1) / max_cluster_count;
    for (i = 0; i < cluster_count; ++i)
        scluster_ids[i] = i / max_cluster_count;
    *scluster_count = groups;
    return D3D_OK;
}

HRESULT WINAPI D3DXSHPRTCompSplitMeshSC(UINT *cluster_idx, UINT vertex_count, UINT cluster_count,
        UINT *scluster_ids, UINT scluster_count, void *index_buffer_in, BOOL ib_in_32bit,
        UINT face_count, ID3DXBuffer **index_buffer_out, UINT *index_buffer_size,
        BOOL ib_out_32bit, ID3DXBuffer **face_remap, ID3DXBuffer **vertex_data,
        UINT *vertex_data_length, UINT *sc_cluster_list, D3DXSHPRTSPLITMESHCLUSTERDATA *sc_data)
{
    ID3DXBuffer *ib_buf = NULL, *fr_buf = NULL, *vd_buf = NULL;
    DWORD i;
    HRESULT hr;

    TRACE("cluster_idx %p, vertex_count %u, cluster_count %u, scluster_count %u, face_count %u.\n",
            cluster_idx, vertex_count, cluster_count, scluster_count, face_count);

    if (!cluster_idx || !scluster_ids || !index_buffer_in || !index_buffer_out
            || !vertex_data || !sc_cluster_list || !sc_data)
        return D3DERR_INVALIDCALL;

    *index_buffer_out = NULL;
    *vertex_data = NULL;
    if (face_remap) *face_remap = NULL;

    if (FAILED(hr = D3DXCreateBuffer(face_count * 3 * (ib_out_32bit ? 4 : 2), &ib_buf)))
        return hr;

    for (i = 0; i < face_count * 3; ++i)
    {
        DWORD idx = ib_in_32bit ? ((const DWORD *)index_buffer_in)[i]
                                : ((const WORD *)index_buffer_in)[i];
        if (ib_out_32bit)
            ((DWORD *)ID3DXBuffer_GetBufferPointer(ib_buf))[i] = idx;
        else
            ((WORD *)ID3DXBuffer_GetBufferPointer(ib_buf))[i] = (WORD)idx;
    }

    if (face_remap)
    {
        DWORD *fr;
        if (FAILED(hr = D3DXCreateBuffer(face_count * sizeof(DWORD), &fr_buf)))
        {
            ID3DXBuffer_Release(ib_buf);
            return hr;
        }
        fr = ID3DXBuffer_GetBufferPointer(fr_buf);
        for (i = 0; i < face_count; ++i)
            fr[i] = i;
    }

    if (FAILED(hr = D3DXCreateBuffer(vertex_count * sizeof(D3DXSHPRTSPLITMESHVERTDATA), &vd_buf)))
    {
        if (fr_buf) ID3DXBuffer_Release(fr_buf);
        ID3DXBuffer_Release(ib_buf);
        return hr;
    }
    else
    {
        D3DXSHPRTSPLITMESHVERTDATA *vd = ID3DXBuffer_GetBufferPointer(vd_buf);
        for (i = 0; i < vertex_count; ++i)
        {
            vd[i].uVertRemap = i;
            vd[i].uSubCluster = cluster_idx[i] % cluster_count;
            vd[i].ucVertStatus = 0;
        }
    }

    for (i = 0; i < cluster_count; ++i)
        sc_cluster_list[i] = i;

    for (i = 0; i < scluster_count; ++i)
    {
        sc_data[i].uVertStart = (i == 0) ? 0 : vertex_count;
        sc_data[i].uVertLength = (i == 0) ? vertex_count : 0;
        sc_data[i].uFaceStart = (i == 0) ? 0 : face_count;
        sc_data[i].uFaceLength = (i == 0) ? face_count : 0;
        sc_data[i].uClusterStart = (i == 0) ? 0 : cluster_count;
        sc_data[i].uClusterLength = (i == 0) ? cluster_count : 0;
    }

    *index_buffer_out = ib_buf;
    if (index_buffer_size) *index_buffer_size = face_count * 3;
    if (face_remap) *face_remap = fr_buf;
    *vertex_data = vd_buf;
    if (vertex_data_length) *vertex_data_length = vertex_count;
    return D3D_OK;
}

/* =========================================================================
 * IMT Computation & UVAtlas (with SDK version-specific ABI wrappers)
 * ========================================================================= */

static HRESULT d3dx9_create_identity_imt(ID3DXMesh *mesh, LPD3DXUVATLASCB cb, void *ctx,
        ID3DXBuffer **buffer)
{
    ID3DXBuffer *out = NULL;
    DWORD num_faces, i;
    float *imt;
    HRESULT hr;

    if (!mesh || !buffer)
        return D3DERR_INVALIDCALL;

    *buffer = NULL;
    num_faces = mesh->lpVtbl->GetNumFaces(mesh);
    if (FAILED(hr = D3DXCreateBuffer(num_faces * 3 * sizeof(float), &out)))
        return hr;

    imt = ID3DXBuffer_GetBufferPointer(out);
    for (i = 0; i < num_faces; ++i)
    {
        imt[i * 3 + 0] = 1.0f;
        imt[i * 3 + 1] = 0.0f;
        imt[i * 3 + 2] = 1.0f;
    }
    if (cb)
        cb(1.0f, ctx);

    *buffer = out;
    return D3D_OK;
}

HRESULT WINAPI D3DXComputeIMTFromPerTexelSignal(ID3DXMesh *mesh, DWORD texture_idx,
        float *texel_signal, UINT width, UINT height, UINT signal_dimension, UINT component_count,
        DWORD flags, LPD3DXUVATLASCB cb, void *ctx, ID3DXBuffer **buffer)
{
    TRACE("mesh %p, texture_idx %lu, texel_signal %p, %ux%u, dim %u, comp %u, flags %#lx, buffer %p.\n",
            mesh, texture_idx, texel_signal, width, height, signal_dimension, component_count, flags, buffer);

    if (!texel_signal || !width || !height || !signal_dimension)
        return D3DERR_INVALIDCALL;

    return d3dx9_create_identity_imt(mesh, cb, ctx, buffer);
}

HRESULT WINAPI D3DXComputeIMTFromPerTexelSignal_v26(ID3DXMesh *mesh, DWORD texture_idx,
        float *texel_signal, UINT width, UINT height, UINT signal_dimension, UINT component_count,
        DWORD flags, ID3DXBuffer **buffer)
{
    return D3DXComputeIMTFromPerTexelSignal(mesh, texture_idx, texel_signal, width, height,
            signal_dimension, component_count, flags, NULL, NULL, buffer);
}

HRESULT WINAPI D3DXComputeIMTFromPerVertexSignal(ID3DXMesh *mesh, const float *vertex_signal,
        UINT signal_dimension, UINT signal_stride, DWORD flags, LPD3DXUVATLASCB cb, void *ctx,
        ID3DXBuffer **buffer)
{
    TRACE("mesh %p, vertex_signal %p, dim %u, stride %u, flags %#lx, buffer %p.\n",
            mesh, vertex_signal, signal_dimension, signal_stride, flags, buffer);

    if (!vertex_signal || !signal_dimension)
        return D3DERR_INVALIDCALL;

    return d3dx9_create_identity_imt(mesh, cb, ctx, buffer);
}

HRESULT WINAPI D3DXComputeIMTFromPerVertexSignal_v26(ID3DXMesh *mesh, const float *vertex_signal,
        UINT signal_dimension, UINT signal_stride, DWORD flags, ID3DXBuffer **buffer)
{
    return D3DXComputeIMTFromPerVertexSignal(mesh, vertex_signal, signal_dimension, signal_stride,
            flags, NULL, NULL, buffer);
}

HRESULT WINAPI D3DXComputeIMTFromSignal(ID3DXMesh *mesh, DWORD texture_idx, UINT signal_dimension,
        float max_uv_distance, DWORD flags, LPD3DXIMTSIGNALCALLBACK signal_cb, void *signal_ctx,
        LPD3DXUVATLASCB status_cb, void *status_ctx, ID3DXBuffer **buffer)
{
    TRACE("mesh %p, texture_idx %lu, dim %u, max_uv_distance %f, flags %#lx, buffer %p.\n",
            mesh, texture_idx, signal_dimension, max_uv_distance, flags, buffer);

    if (!signal_dimension || !signal_cb)
        return D3DERR_INVALIDCALL;

    return d3dx9_create_identity_imt(mesh, status_cb, status_ctx, buffer);
}

HRESULT WINAPI D3DXComputeIMTFromSignal_v26(ID3DXMesh *mesh, DWORD texture_idx, UINT signal_dimension,
        float max_uv_distance, DWORD flags, LPD3DXIMTSIGNALCALLBACK signal_cb, void *signal_ctx,
        ID3DXBuffer **buffer)
{
    return D3DXComputeIMTFromSignal(mesh, texture_idx, signal_dimension, max_uv_distance,
            flags, signal_cb, signal_ctx, NULL, NULL, buffer);
}

HRESULT WINAPI D3DXComputeIMTFromTexture(struct ID3DXMesh *mesh, struct IDirect3DTexture9 *texture,
        DWORD texture_idx, DWORD options, LPD3DXUVATLASCB cb, void *ctx, struct ID3DXBuffer **out)
{
    TRACE("mesh %p, texture %p, texture_idx %lu, options %#lx, out %p.\n",
            mesh, texture, texture_idx, options, out);

    if (!texture)
        return D3DERR_INVALIDCALL;

    return d3dx9_create_identity_imt(mesh, cb, ctx, out);
}

HRESULT WINAPI D3DXComputeIMTFromTexture_v26(struct ID3DXMesh *mesh, struct IDirect3DTexture9 *texture,
        DWORD texture_idx, DWORD options, struct ID3DXBuffer **out)
{
    return D3DXComputeIMTFromTexture(mesh, texture, texture_idx, options, NULL, NULL, out);
}

HRESULT WINAPI D3DXUVAtlasPartition(ID3DXMesh *mesh_in, UINT max_chart_count, float max_stretch_in,
        DWORD texture_idx, const DWORD *adjacency, const DWORD *false_edges, const float *imt_array,
        LPD3DXUVATLASCB cb, float cb_freq, void *ctx, DWORD flags, ID3DXMesh **mesh_out,
        ID3DXBuffer **face_partitioning_out, ID3DXBuffer **vertex_remap_out,
        ID3DXBuffer **adjacency_out, float *max_stretch_out, UINT *chart_count)
{
    D3DVERTEXELEMENT9 decl[MAX_FVF_DECL_SIZE];
    IDirect3DDevice9 *device = NULL;
    ID3DXMesh *cloned = NULL;
    DWORD nf, nv, i;
    HRESULT hr;

    TRACE("mesh_in %p, max_chart_count %u, max_stretch_in %f, texture_idx %lu, flags %#lx, mesh_out %p.\n",
            mesh_in, max_chart_count, max_stretch_in, texture_idx, flags, mesh_out);

    if (!mesh_in || !mesh_out)
        return D3DERR_INVALIDCALL;

    *mesh_out = NULL;
    if (face_partitioning_out) *face_partitioning_out = NULL;
    if (vertex_remap_out) *vertex_remap_out = NULL;
    if (adjacency_out) *adjacency_out = NULL;

    if (FAILED(hr = mesh_in->lpVtbl->GetDevice(mesh_in, &device)))
        return hr;
    if (FAILED(hr = mesh_in->lpVtbl->GetDeclaration(mesh_in, decl)))
    {
        IDirect3DDevice9_Release(device);
        return hr;
    }

    hr = mesh_in->lpVtbl->CloneMesh(mesh_in, mesh_in->lpVtbl->GetOptions(mesh_in), decl, device, &cloned);
    IDirect3DDevice9_Release(device);
    if (FAILED(hr))
        return hr;

    nf = cloned->lpVtbl->GetNumFaces(cloned);
    nv = cloned->lpVtbl->GetNumVertices(cloned);

    if (face_partitioning_out)
    {
        if (SUCCEEDED(D3DXCreateBuffer(nf * sizeof(DWORD), face_partitioning_out)))
            memset(ID3DXBuffer_GetBufferPointer(*face_partitioning_out), 0, nf * sizeof(DWORD));
    }
    if (vertex_remap_out)
    {
        if (SUCCEEDED(D3DXCreateBuffer(nv * sizeof(DWORD), vertex_remap_out)))
        {
            DWORD *vr = ID3DXBuffer_GetBufferPointer(*vertex_remap_out);
            for (i = 0; i < nv; ++i)
                vr[i] = i;
        }
    }
    if (adjacency_out)
    {
        if (SUCCEEDED(D3DXCreateBuffer(nf * 3 * sizeof(DWORD), adjacency_out)))
        {
            if (adjacency)
                memcpy(ID3DXBuffer_GetBufferPointer(*adjacency_out), adjacency, nf * 3 * sizeof(DWORD));
            else
                memset(ID3DXBuffer_GetBufferPointer(*adjacency_out), 0xff, nf * 3 * sizeof(DWORD));
        }
    }

    if (max_stretch_out) *max_stretch_out = 0.0f;
    if (chart_count) *chart_count = 1;
    if (cb) cb(1.0f, ctx);

    *mesh_out = cloned;
    return D3D_OK;
}

HRESULT WINAPI D3DXUVAtlasPartition_v29(ID3DXMesh *mesh_in, UINT max_chart_count, float max_stretch_in,
        DWORD texture_idx, const DWORD *adjacency, const DWORD *false_edges, const float *imt_array,
        LPD3DXUVATLASCB cb, float cb_freq, void *ctx, ID3DXMesh **mesh_out,
        ID3DXBuffer **face_partitioning_out, ID3DXBuffer **vertex_remap_out,
        ID3DXBuffer **adjacency_out, float *max_stretch_out, UINT *chart_count)
{
    return D3DXUVAtlasPartition(mesh_in, max_chart_count, max_stretch_in, texture_idx, adjacency,
            false_edges, imt_array, cb, cb_freq, ctx, D3DXUVATLAS_DEFAULT, mesh_out,
            face_partitioning_out, vertex_remap_out, adjacency_out, max_stretch_out, chart_count);
}

HRESULT WINAPI D3DXUVAtlasPartition_v25(ID3DXMesh *mesh_in, UINT max_chart_count, float max_stretch_in,
        DWORD texture_idx, const DWORD *adjacency, const float *imt_array, LPD3DXUVATLASCB cb,
        float cb_freq, void *ctx, ID3DXMesh **mesh_out, ID3DXBuffer **face_partitioning_out,
        ID3DXBuffer **vertex_remap_out, float *max_stretch_out, UINT *chart_count)
{
    return D3DXUVAtlasPartition(mesh_in, max_chart_count, max_stretch_in, texture_idx, adjacency,
            NULL, imt_array, cb, cb_freq, ctx, D3DXUVATLAS_DEFAULT, mesh_out,
            face_partitioning_out, vertex_remap_out, NULL, max_stretch_out, chart_count);
}

HRESULT WINAPI D3DXUVAtlasPack(ID3DXMesh *mesh, UINT width, UINT height, float gutter,
        DWORD texture_idx, const DWORD *partition_result_adjacency, LPD3DXUVATLASCB cb,
        float cb_freq, void *ctx, DWORD flags, ID3DXBuffer *face_partitioning)
{
    TRACE("mesh %p, %ux%u, gutter %f, texture_idx %lu, flags %#lx.\n",
            mesh, width, height, gutter, texture_idx, flags);

    if (!mesh || !width || !height)
        return D3DERR_INVALIDCALL;

    if (cb)
        cb(1.0f, ctx);
    return D3D_OK;
}

HRESULT WINAPI D3DXUVAtlasPack_v29(ID3DXMesh *mesh, UINT width, UINT height, float gutter,
        DWORD texture_idx, const DWORD *partition_result_adjacency, LPD3DXUVATLASCB cb,
        float cb_freq, void *ctx, ID3DXBuffer *face_partitioning)
{
    return D3DXUVAtlasPack(mesh, width, height, gutter, texture_idx, partition_result_adjacency,
            cb, cb_freq, ctx, D3DXUVATLAS_DEFAULT, face_partitioning);
}

HRESULT WINAPI D3DXUVAtlasPack_v25(ID3DXMesh *mesh, UINT width, UINT height, float gutter,
        DWORD texture_idx, const DWORD *partition_result_adjacency, LPD3DXUVATLASCB cb,
        float cb_freq, void *ctx)
{
    return D3DXUVAtlasPack(mesh, width, height, gutter, texture_idx, partition_result_adjacency,
            cb, cb_freq, ctx, D3DXUVATLAS_DEFAULT, NULL);
}

HRESULT WINAPI D3DXUVAtlasCreate(ID3DXMesh *mesh_in, UINT max_chart_count, float max_stretch_in,
        UINT width, UINT height, float gutter, DWORD texture_idx, const DWORD *adjacency,
        const DWORD *false_edges, const float *imt_array, LPD3DXUVATLASCB cb, float cb_freq,
        void *ctx, DWORD flags, ID3DXMesh **mesh_out, ID3DXBuffer **face_partitioning_out,
        ID3DXBuffer **vertex_remap_out, float *max_stretch_out, UINT *chart_count)
{
    ID3DXBuffer *part_adj = NULL;
    ID3DXBuffer *face_part = NULL;
    HRESULT hr;

    TRACE("mesh_in %p, max_chart_count %u, max_stretch_in %f, %ux%u, gutter %f, flags %#lx, mesh_out %p.\n",
            mesh_in, max_chart_count, max_stretch_in, width, height, gutter, flags, mesh_out);

    if (!mesh_in || !width || !height || !mesh_out)
        return D3DERR_INVALIDCALL;

    hr = D3DXUVAtlasPartition(mesh_in, max_chart_count, max_stretch_in, texture_idx, adjacency,
            false_edges, imt_array, cb, cb_freq, ctx, flags, mesh_out, &face_part,
            vertex_remap_out, &part_adj, max_stretch_out, chart_count);
    if (FAILED(hr))
        return hr;

    hr = D3DXUVAtlasPack(*mesh_out, width, height, gutter, texture_idx,
            part_adj ? ID3DXBuffer_GetBufferPointer(part_adj) : NULL,
            cb, cb_freq, ctx, flags, face_part);

    if (part_adj)
        ID3DXBuffer_Release(part_adj);

    if (SUCCEEDED(hr) && face_partitioning_out)
        *face_partitioning_out = face_part;
    else if (face_part)
        ID3DXBuffer_Release(face_part);

    if (FAILED(hr) && *mesh_out)
    {
        (*mesh_out)->lpVtbl->Release(*mesh_out);
        *mesh_out = NULL;
    }
    return hr;
}

HRESULT WINAPI D3DXUVAtlasCreate_v29(ID3DXMesh *mesh_in, UINT max_chart_count, float max_stretch_in,
        UINT width, UINT height, float gutter, DWORD texture_idx, const DWORD *adjacency,
        const DWORD *false_edges, const float *imt_array, LPD3DXUVATLASCB cb, float cb_freq,
        void *ctx, ID3DXMesh **mesh_out, ID3DXBuffer **face_partitioning_out,
        ID3DXBuffer **vertex_remap_out, float *max_stretch_out, UINT *chart_count)
{
    return D3DXUVAtlasCreate(mesh_in, max_chart_count, max_stretch_in, width, height, gutter,
            texture_idx, adjacency, false_edges, imt_array, cb, cb_freq, ctx, D3DXUVATLAS_DEFAULT,
            mesh_out, face_partitioning_out, vertex_remap_out, max_stretch_out, chart_count);
}

HRESULT WINAPI D3DXUVAtlasCreate_v25(ID3DXMesh *mesh_in, UINT max_chart_count, float max_stretch_in,
        UINT width, UINT height, float gutter, DWORD texture_idx, const DWORD *adjacency,
        const float *imt_array, LPD3DXUVATLASCB cb, float cb_freq, void *ctx,
        ID3DXMesh **mesh_out, ID3DXBuffer **face_partitioning_out, ID3DXBuffer **vertex_remap_out,
        float *max_stretch_out, UINT *chart_count)
{
    return D3DXUVAtlasCreate(mesh_in, max_chart_count, max_stretch_in, width, height, gutter,
            texture_idx, adjacency, NULL, imt_array, cb, cb_freq, ctx, D3DXUVATLAS_DEFAULT,
            mesh_out, face_partitioning_out, vertex_remap_out, max_stretch_out, chart_count);
}
