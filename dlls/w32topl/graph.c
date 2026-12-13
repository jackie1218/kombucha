/*
 * Active Directory Topology Generator Library (w32topl.dll)
 * Legacy Graph, Vertex, Edge, Ring, and MST implementation
 *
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

#include "w32topl_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(w32topl);

/* =========================================================================
 * Edge helpers & API
 * ========================================================================= */

static BOOL edge_array_add(PTOPL_EDGE_STRUCT **arr, DWORD *count, DWORD *cap,
                           PTOPL_EDGE_STRUCT edge)
{
    DWORD i;
    for (i = 0; i < *count; i++)
    {
        if ((*arr)[i] == edge) return TRUE;
    }
    if (*count >= *cap)
    {
        DWORD new_cap = *cap ? (*cap * 2) : 4;
        PTOPL_EDGE_STRUCT *new_arr = topl_realloc(*arr, new_cap * sizeof(*new_arr));
        if (!new_arr) return FALSE;
        *arr = new_arr;
        *cap = new_cap;
    }
    (*arr)[(*count)++] = edge;
    return TRUE;
}

static void edge_array_remove(PTOPL_EDGE_STRUCT *arr, DWORD *count, PTOPL_EDGE_STRUCT edge)
{
    DWORD i;
    for (i = 0; i < *count; i++)
    {
        if (arr[i] == edge)
        {
            memmove(&arr[i], &arr[i + 1], (*count - i - 1) * sizeof(*arr));
            (*count)--;
            return;
        }
    }
}

TOPL_EDGE WINAPI ToplEdgeCreate(void)
{
    PTOPL_EDGE_STRUCT edge = topl_calloc(sizeof(*edge));
    TRACE("() -> %p\n", edge);
    if (!edge) return NULL;
    edge->ObjectType = eEdge;
    return edge;
}

void WINAPI ToplEdgeInit(TOPL_EDGE edge_arg)
{
    PTOPL_EDGE_STRUCT edge = edge_arg;
    TRACE("(%p)\n", edge);
    if (!edge) return;
    memset(edge, 0, sizeof(*edge));
    edge->ObjectType = eEdge;
}

void WINAPI ToplEdgeDestroy(TOPL_EDGE edge_arg)
{
    PTOPL_EDGE_STRUCT edge = edge_arg;
    TRACE("(%p)\n", edge);
    if (!edge || edge->ObjectType != eEdge) return;
    if (edge->associated)
        ToplEdgeDisassociate(edge);
    edge->from = NULL;
    edge->to = NULL;
    edge->weight = 0;
}

void WINAPI ToplEdgeFree(TOPL_EDGE edge_arg)
{
    PTOPL_EDGE_STRUCT edge = edge_arg;
    TRACE("(%p)\n", edge);
    if (!edge) return;
    ToplEdgeDestroy(edge);
    topl_free(edge);
}

void WINAPI ToplEdgeSetToVertex(TOPL_EDGE edge_arg, TOPL_VERTEX vtx_arg)
{
    PTOPL_EDGE_STRUCT edge = edge_arg;
    if (!edge || edge->ObjectType != eEdge) return;
    edge->to = vtx_arg;
}

TOPL_VERTEX WINAPI ToplEdgeGetToVertex(TOPL_EDGE edge_arg)
{
    PTOPL_EDGE_STRUCT edge = edge_arg;
    if (!edge || edge->ObjectType != eEdge) return NULL;
    return edge->to;
}

void WINAPI ToplEdgeSetFromVertex(TOPL_EDGE edge_arg, TOPL_VERTEX vtx_arg)
{
    PTOPL_EDGE_STRUCT edge = edge_arg;
    if (!edge || edge->ObjectType != eEdge) return;
    edge->from = vtx_arg;
}

TOPL_VERTEX WINAPI ToplEdgeGetFromVertex(TOPL_EDGE edge_arg)
{
    PTOPL_EDGE_STRUCT edge = edge_arg;
    if (!edge || edge->ObjectType != eEdge) return NULL;
    return edge->from;
}

void WINAPI ToplEdgeAssociate(TOPL_EDGE edge_arg)
{
    PTOPL_EDGE_STRUCT edge = edge_arg;
    TRACE("(%p)\n", edge);
    if (!edge || edge->ObjectType != eEdge) return;
    if (edge->from && edge->from->ObjectType == eVertex)
        edge_array_add(&edge->from->out_edges, &edge->from->out_count, &edge->from->out_cap, edge);
    if (edge->to && edge->to->ObjectType == eVertex)
        edge_array_add(&edge->to->in_edges, &edge->to->in_count, &edge->to->in_cap, edge);
    edge->associated = TRUE;
}

void WINAPI ToplEdgeDisassociate(TOPL_EDGE edge_arg)
{
    PTOPL_EDGE_STRUCT edge = edge_arg;
    TRACE("(%p)\n", edge);
    if (!edge || edge->ObjectType != eEdge) return;
    if (edge->from && edge->from->ObjectType == eVertex)
        edge_array_remove(edge->from->out_edges, &edge->from->out_count, edge);
    if (edge->to && edge->to->ObjectType == eVertex)
        edge_array_remove(edge->to->in_edges, &edge->to->in_count, edge);
    edge->associated = FALSE;
}

void WINAPI ToplEdgeSetWeight(TOPL_EDGE edge_arg, DWORD weight)
{
    PTOPL_EDGE_STRUCT edge = edge_arg;
    if (!edge || edge->ObjectType != eEdge) return;
    edge->weight = weight;
}

DWORD WINAPI ToplEdgeGetWeight(TOPL_EDGE edge_arg)
{
    PTOPL_EDGE_STRUCT edge = edge_arg;
    if (!edge || edge->ObjectType != eEdge) return 0;
    return edge->weight;
}

/* =========================================================================
 * Vertex API
 * ========================================================================= */

TOPL_VERTEX WINAPI ToplVertexCreate(void)
{
    PTOPL_VERTEX_STRUCT vtx = topl_calloc(sizeof(*vtx));
    TRACE("() -> %p\n", vtx);
    if (!vtx) return NULL;
    vtx->ObjectType = eVertex;
    return vtx;
}

void WINAPI ToplVertexInit(TOPL_VERTEX vtx_arg)
{
    PTOPL_VERTEX_STRUCT vtx = vtx_arg;
    TRACE("(%p)\n", vtx);
    if (!vtx) return;
    memset(vtx, 0, sizeof(*vtx));
    vtx->ObjectType = eVertex;
}

void WINAPI ToplVertexDestroy(TOPL_VERTEX vtx_arg)
{
    PTOPL_VERTEX_STRUCT vtx = vtx_arg;
    TRACE("(%p)\n", vtx);
    if (!vtx || vtx->ObjectType != eVertex) return;
    topl_free(vtx->in_edges);
    topl_free(vtx->out_edges);
    vtx->in_edges = NULL;
    vtx->out_edges = NULL;
    vtx->in_count = vtx->in_cap = 0;
    vtx->out_count = vtx->out_cap = 0;
    vtx->parent = NULL;
}

void WINAPI ToplVertexFree(TOPL_VERTEX vtx_arg)
{
    PTOPL_VERTEX_STRUCT vtx = vtx_arg;
    TRACE("(%p)\n", vtx);
    if (!vtx) return;
    ToplVertexDestroy(vtx);
    topl_free(vtx);
}

void WINAPI ToplVertexSetId(TOPL_VERTEX vtx_arg, DWORD id)
{
    PTOPL_VERTEX_STRUCT vtx = vtx_arg;
    if (!vtx || vtx->ObjectType != eVertex) return;
    vtx->id = id;
}

DWORD WINAPI ToplVertexGetId(TOPL_VERTEX vtx_arg)
{
    PTOPL_VERTEX_STRUCT vtx = vtx_arg;
    if (!vtx || vtx->ObjectType != eVertex) return 0;
    return vtx->id;
}

DWORD WINAPI ToplVertexNumberOfInEdges(TOPL_VERTEX vtx_arg)
{
    PTOPL_VERTEX_STRUCT vtx = vtx_arg;
    if (!vtx || vtx->ObjectType != eVertex) return 0;
    return vtx->in_count;
}

TOPL_EDGE WINAPI ToplVertexGetInEdge(TOPL_VERTEX vtx_arg, DWORD index)
{
    PTOPL_VERTEX_STRUCT vtx = vtx_arg;
    if (!vtx || vtx->ObjectType != eVertex || index >= vtx->in_count)
        return NULL;
    return vtx->in_edges[index];
}

DWORD WINAPI ToplVertexNumberOfOutEdges(TOPL_VERTEX vtx_arg)
{
    PTOPL_VERTEX_STRUCT vtx = vtx_arg;
    if (!vtx || vtx->ObjectType != eVertex) return 0;
    return vtx->out_count;
}

TOPL_EDGE WINAPI ToplVertexGetOutEdge(TOPL_VERTEX vtx_arg, DWORD index)
{
    PTOPL_VERTEX_STRUCT vtx = vtx_arg;
    if (!vtx || vtx->ObjectType != eVertex || index >= vtx->out_count)
        return NULL;
    return vtx->out_edges[index];
}

void WINAPI ToplVertexSetParent(TOPL_VERTEX vtx_arg, TOPL_VERTEX parent_arg)
{
    PTOPL_VERTEX_STRUCT vtx = vtx_arg;
    if (!vtx || vtx->ObjectType != eVertex) return;
    vtx->parent = parent_arg;
}

TOPL_VERTEX WINAPI ToplVertexGetParent(TOPL_VERTEX vtx_arg)
{
    PTOPL_VERTEX_STRUCT vtx = vtx_arg;
    if (!vtx || vtx->ObjectType != eVertex) return NULL;
    return vtx->parent;
}

/* =========================================================================
 * Graph API (incl. Ring & MST)
 * ========================================================================= */

TOPL_GRAPH WINAPI ToplGraphCreate(void)
{
    PTOPL_GRAPH_STRUCT graph = topl_calloc(sizeof(*graph));
    TRACE("() -> %p\n", graph);
    if (!graph) return NULL;
    graph->ObjectType = eGraph;
    graph->vertices = ToplListCreate();
    if (!graph->vertices)
    {
        topl_free(graph);
        return NULL;
    }
    return graph;
}

void WINAPI ToplGraphInit(TOPL_GRAPH graph_arg)
{
    PTOPL_GRAPH_STRUCT graph = graph_arg;
    TRACE("(%p)\n", graph);
    if (!graph) return;
    memset(graph, 0, sizeof(*graph));
    graph->ObjectType = eGraph;
    graph->vertices = ToplListCreate();
}

void WINAPI ToplGraphDestroy(TOPL_GRAPH graph_arg)
{
    PTOPL_GRAPH_STRUCT graph = graph_arg;
    TRACE("(%p)\n", graph);
    if (!graph || graph->ObjectType != eGraph) return;
    if (graph->vertices)
    {
        ToplListFree(graph->vertices, FALSE);
        graph->vertices = NULL;
    }
}

void WINAPI ToplGraphFree(TOPL_GRAPH graph_arg, BOOLEAN recursive)
{
    PTOPL_GRAPH_STRUCT graph = graph_arg;
    TRACE("(%p, %u)\n", graph, recursive);
    if (!graph || graph->ObjectType != eGraph) return;
    if (graph->vertices)
    {
        ToplListFree(graph->vertices, recursive);
        graph->vertices = NULL;
    }
    topl_free(graph);
}

void WINAPI ToplGraphAddVertex(TOPL_GRAPH graph_arg, TOPL_VERTEX vtx_arg, void *user_data)
{
    PTOPL_GRAPH_STRUCT graph = graph_arg;
    PTOPL_VERTEX_STRUCT vtx = vtx_arg;

    TRACE("(%p, %p, %p)\n", graph, vtx, user_data);
    if (!graph || graph->ObjectType != eGraph || !vtx || vtx->ObjectType != eVertex)
        return;

    vtx->user_data = user_data;
    ToplListAddElem(graph->vertices, vtx);
}

TOPL_VERTEX WINAPI ToplGraphRemoveVertex(TOPL_GRAPH graph_arg, TOPL_VERTEX vtx_arg)
{
    PTOPL_GRAPH_STRUCT graph = graph_arg;
    TRACE("(%p, %p)\n", graph, vtx_arg);
    if (!graph || graph->ObjectType != eGraph) return NULL;
    return ToplListRemoveElem(graph->vertices, vtx_arg);
}

void WINAPI ToplGraphSetVertexIter(TOPL_GRAPH graph_arg, TOPL_ITERATOR iter_arg)
{
    PTOPL_GRAPH_STRUCT graph = graph_arg;
    if (!graph || graph->ObjectType != eGraph) return;
    ToplListSetIter(graph->vertices, iter_arg);
}

DWORD WINAPI ToplGraphNumberOfVertices(TOPL_GRAPH graph_arg)
{
    PTOPL_GRAPH_STRUCT graph = graph_arg;
    if (!graph || graph->ObjectType != eGraph) return 0;
    return ToplListNumberOfElements(graph->vertices);
}

#define TOPL_RING_TWO_WAY 0x00000001

static int __cdecl compare_vertex_id(const void *a, const void *b)
{
    const PTOPL_VERTEX_STRUCT va = *(const PTOPL_VERTEX_STRUCT *)a;
    const PTOPL_VERTEX_STRUCT vb = *(const PTOPL_VERTEX_STRUCT *)b;
    if (va->id < vb->id) return -1;
    if (va->id > vb->id) return 1;
    return 0;
}

void WINAPI ToplGraphMakeRing(TOPL_GRAPH graph_arg, DWORD flags, TOPL_LIST edges_to_keep,
                              TOPL_EDGE **edges_to_add, ULONG *num_edges_to_add)
{
    PTOPL_GRAPH_STRUCT graph = graph_arg;
    DWORD n, i;
    PTOPL_VERTEX_STRUCT *vlist;
    PTOPL_LIST_ELEMENT cur;
    TOPL_EDGE *created = NULL;
    ULONG created_count = 0, cap;
    BOOL two_way = (flags & TOPL_RING_TWO_WAY) != 0;

    TRACE("(%p, %#lx, %p, %p, %p)\n", graph, flags, edges_to_keep, edges_to_add, num_edges_to_add);

    if (edges_to_add) *edges_to_add = NULL;
    if (num_edges_to_add) *num_edges_to_add = 0;

    if (!graph || graph->ObjectType != eGraph) return;
    n = ToplGraphNumberOfVertices(graph);
    if (n < 2) return;

    vlist = topl_alloc(n * sizeof(*vlist));
    if (!vlist) return;

    i = 0;
    for (cur = graph->vertices->head; cur && i < n; cur = cur->next)
        vlist[i++] = (PTOPL_VERTEX_STRUCT)cur;
    n = i;
    qsort(vlist, n, sizeof(*vlist), compare_vertex_id);

    cap = two_way ? (2 * n) : n;
    created = topl_calloc(cap * sizeof(*created));
    if (!created)
    {
        topl_free(vlist);
        return;
    }

    for (i = 0; i < n; i++)
    {
        PTOPL_VERTEX_STRUCT u = vlist[i];
        PTOPL_VERTEX_STRUCT v = vlist[(i + 1) % n];
        PTOPL_EDGE_STRUCT e = ToplEdgeCreate();
        if (e)
        {
            ToplEdgeSetFromVertex(e, u);
            ToplEdgeSetToVertex(e, v);
            ToplEdgeAssociate(e);
            created[created_count++] = e;
            if (edges_to_keep)
                ToplListAddElem(edges_to_keep, e);
        }
        if (two_way && n > 2)
        {
            PTOPL_EDGE_STRUCT rev = ToplEdgeCreate();
            if (rev)
            {
                ToplEdgeSetFromVertex(rev, v);
                ToplEdgeSetToVertex(rev, u);
                ToplEdgeAssociate(rev);
                created[created_count++] = rev;
                if (edges_to_keep)
                    ToplListAddElem(edges_to_keep, rev);
            }
        }
    }

    topl_free(vlist);

    if (edges_to_add && num_edges_to_add)
    {
        *edges_to_add = created;
        *num_edges_to_add = created_count;
    }
    else
    {
        topl_free(created);
    }
}

static DWORD uf_find(DWORD *parent, DWORD x)
{
    while (parent[x] != x)
    {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

static int __cdecl compare_edge_weight(const void *a, const void *b)
{
    const PTOPL_EDGE_STRUCT ea = *(const PTOPL_EDGE_STRUCT *)a;
    const PTOPL_EDGE_STRUCT eb = *(const PTOPL_EDGE_STRUCT *)b;
    if (ea->weight < eb->weight) return -1;
    if (ea->weight > eb->weight) return 1;
    return 0;
}

static DWORD find_vtx_index(PTOPL_VERTEX_STRUCT *vlist, DWORD n, PTOPL_VERTEX_STRUCT target)
{
    DWORD i;
    for (i = 0; i < n; i++)
        if (vlist[i] == target) return i;
    return ~0u;
}

TOPL_EDGE *WINAPI ToplGraphFindEdgesForMST(TOPL_GRAPH graph_arg, TOPL_VERTEX root_vtx,
                                           TOPL_VERTEX interesting_vtx,
                                           TOPL_EDGE **edges_out, ULONG *num_edges_out)
{
    PTOPL_GRAPH_STRUCT graph = graph_arg;
    PTOPL_VERTEX_STRUCT focus = interesting_vtx ? interesting_vtx : root_vtx;
    DWORD n, i, j, edge_count = 0, edge_cap = 0;
    PTOPL_VERTEX_STRUCT *vlist;
    PTOPL_EDGE_STRUCT *all_edges = NULL;
    PTOPL_LIST_ELEMENT cur;
    DWORD *uf_parent;
    TOPL_EDGE *result = NULL;
    ULONG res_count = 0;

    TRACE("(%p, %p, %p, %p, %p)\n", graph, root_vtx, interesting_vtx, edges_out, num_edges_out);

    if (edges_out) *edges_out = NULL;
    if (num_edges_out) *num_edges_out = 0;
    if (!graph || graph->ObjectType != eGraph) return NULL;

    n = ToplGraphNumberOfVertices(graph);
    if (n < 2) return NULL;

    vlist = topl_alloc(n * sizeof(*vlist));
    uf_parent = topl_alloc(n * sizeof(*uf_parent));
    if (!vlist || !uf_parent)
    {
        topl_free(vlist);
        topl_free(uf_parent);
        return NULL;
    }

    i = 0;
    for (cur = graph->vertices->head; cur && i < n; cur = cur->next)
    {
        vlist[i] = (PTOPL_VERTEX_STRUCT)cur;
        uf_parent[i] = i;
        edge_cap += vlist[i]->out_count;
        i++;
    }
    n = i;

    if (edge_cap > 0)
    {
        all_edges = topl_alloc(edge_cap * sizeof(*all_edges));
        if (all_edges)
        {
            for (i = 0; i < n; i++)
            {
                for (j = 0; j < vlist[i]->out_count; j++)
                    all_edges[edge_count++] = vlist[i]->out_edges[j];
            }
            qsort(all_edges, edge_count, sizeof(*all_edges), compare_edge_weight);

            result = topl_calloc((n - 1) * sizeof(*result));
            if (result)
            {
                for (i = 0; i < edge_count && res_count < n - 1; i++)
                {
                    PTOPL_EDGE_STRUCT e = all_edges[i];
                    DWORD u = find_vtx_index(vlist, n, e->from);
                    DWORD v = find_vtx_index(vlist, n, e->to);
                    DWORD ru, rv;
                    if (u == ~0u || v == ~0u) continue;
                    ru = uf_find(uf_parent, u);
                    rv = uf_find(uf_parent, v);
                    if (ru != rv)
                    {
                        uf_parent[ru] = rv;
                        if (!focus || e->from == focus || e->to == focus)
                            result[res_count++] = e;
                    }
                }
            }
            topl_free(all_edges);
        }
    }

    topl_free(vlist);
    topl_free(uf_parent);

    if (res_count == 0)
    {
        topl_free(result);
        return NULL;
    }

    if (edges_out) *edges_out = result;
    if (num_edges_out) *num_edges_out = res_count;
    return result;
}
