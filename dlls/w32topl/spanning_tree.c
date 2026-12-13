/*
 * Active Directory Topology Generator Library (w32topl.dll)
 * Multi-edge Spanning-Tree Graph State implementation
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

#define GRAPH_STATE_MAGIC 0x47535441u

typedef struct _TOPL_GRAPH_STATE_STRUCT
{
    DWORD magic;
    void **vertex_names;
    DWORD num_vertices;
    TOPL_COMPARISON_FUNC vn_comp;
    TOPL_SCHEDULE_CACHE sched_cache;

    PTOPL_MULTI_EDGE *edges;
    DWORD num_edges;
    DWORD cap_edges;

    PTOPL_MULTI_EDGE_SET *edge_sets;
    DWORD num_edge_sets;
    DWORD cap_edge_sets;
} TOPL_GRAPH_STATE_STRUCT, *PTOPL_GRAPH_STATE_STRUCT;

static int compare_vtx_names(const TOPL_GRAPH_STATE_STRUCT *gs, const void *a, const void *b)
{
    if (gs->vn_comp)
        return gs->vn_comp(a, b);
    return (a < b) ? -1 : (a > b ? 1 : 0);
}

static DWORD find_vertex_index(const TOPL_GRAPH_STATE_STRUCT *gs, const void *name)
{
    DWORD i;
    if (!gs || !name) return ~0u;
    for (i = 0; i < gs->num_vertices; i++)
    {
        if (compare_vtx_names(gs, gs->vertex_names[i], name) == 0)
            return i;
    }
    return ~0u;
}

PTOPL_GRAPH_STATE_STRUCT WINAPI ToplMakeGraphState(void **vertex_names, DWORD num_vertices,
                                                   TOPL_COMPARISON_FUNC vn_comp,
                                                   TOPL_SCHEDULE_CACHE sched_cache)
{
    PTOPL_GRAPH_STATE_STRUCT gs;

    TRACE("(%p, %lu, %p, %p)\n", vertex_names, num_vertices, vn_comp, sched_cache);
    if (num_vertices && !vertex_names) return NULL;

    gs = topl_calloc(sizeof(*gs));
    if (!gs) return NULL;

    gs->magic = GRAPH_STATE_MAGIC;
    gs->num_vertices = num_vertices;
    gs->vn_comp = vn_comp;
    gs->sched_cache = sched_cache;

    if (num_vertices)
    {
        gs->vertex_names = topl_alloc(num_vertices * sizeof(void *));
        if (!gs->vertex_names)
        {
            topl_free(gs);
            return NULL;
        }
        memcpy(gs->vertex_names, vertex_names, num_vertices * sizeof(void *));
    }
    return gs;
}

PTOPL_MULTI_EDGE WINAPI ToplAddEdgeToGraph(PTOPL_GRAPH_STATE_STRUCT gs, DWORD num_vtx,
                                           DWORD edge_type, PTOPL_REPL_INFO ri)
{
    PTOPL_MULTI_EDGE edge;
    size_t sz;

    TRACE("(%p, %lu, %lu, %p)\n", gs, num_vtx, edge_type, ri);
    if (!gs || gs->magic != GRAPH_STATE_MAGIC || num_vtx < 2)
        return NULL;

    sz = sizeof(TOPL_MULTI_EDGE) + (num_vtx - 1) * sizeof(TOPL_NAME_STRUCT);
    edge = topl_calloc(sz);
    if (!edge) return NULL;

    edge->numVertices = num_vtx;
    edge->edgeType = edge_type;
    if (ri)
        edge->ri = *ri;

    if (gs->num_edges >= gs->cap_edges)
    {
        DWORD new_cap = gs->cap_edges ? (gs->cap_edges * 2) : 8;
        PTOPL_MULTI_EDGE *new_arr = topl_realloc(gs->edges, new_cap * sizeof(*new_arr));
        if (!new_arr)
        {
            topl_free(edge);
            return NULL;
        }
        gs->edges = new_arr;
        gs->cap_edges = new_cap;
    }

    gs->edges[gs->num_edges++] = edge;
    return edge;
}

void WINAPI ToplEdgeSetVtx(PTOPL_GRAPH_STATE_STRUCT gs, PTOPL_MULTI_EDGE edge,
                           DWORD which_vtx, void *vtx_name)
{
    TRACE("(%p, %p, %lu, %p)\n", gs, edge, which_vtx, vtx_name);
    if (!gs || gs->magic != GRAPH_STATE_MAGIC || !edge) return;
    if (which_vtx >= edge->numVertices) return;
    edge->vertexNames[which_vtx].name = vtx_name;
}

void WINAPI ToplAddEdgeSetToGraph(PTOPL_GRAPH_STATE_STRUCT gs, PTOPL_MULTI_EDGE_SET edge_set)
{
    PTOPL_MULTI_EDGE_SET copy;

    TRACE("(%p, %p)\n", gs, edge_set);
    if (!gs || gs->magic != GRAPH_STATE_MAGIC || !edge_set) return;

    copy = topl_calloc(sizeof(*copy));
    if (!copy) return;
    copy->numMultiEdges = edge_set->numMultiEdges;
    if (edge_set->numMultiEdges && edge_set->multiEdgeList)
    {
        copy->multiEdgeList = topl_alloc(edge_set->numMultiEdges * sizeof(PTOPL_MULTI_EDGE));
        if (!copy->multiEdgeList)
        {
            topl_free(copy);
            return;
        }
        memcpy(copy->multiEdgeList, edge_set->multiEdgeList,
               edge_set->numMultiEdges * sizeof(PTOPL_MULTI_EDGE));
    }

    if (gs->num_edge_sets >= gs->cap_edge_sets)
    {
        DWORD new_cap = gs->cap_edge_sets ? (gs->cap_edge_sets * 2) : 4;
        PTOPL_MULTI_EDGE_SET *new_arr = topl_realloc(gs->edge_sets, new_cap * sizeof(*new_arr));
        if (!new_arr)
        {
            topl_free(copy->multiEdgeList);
            topl_free(copy);
            return;
        }
        gs->edge_sets = new_arr;
        gs->cap_edge_sets = new_cap;
    }
    gs->edge_sets[gs->num_edge_sets++] = copy;
}

struct candidate_pair
{
    DWORD u;
    DWORD v;
    DWORD cost;
    DWORD edge_type;
    TOPL_REPL_INFO ri;
};

static int __cdecl compare_candidate_pair(const void *a, const void *b)
{
    const struct candidate_pair *pa = a;
    const struct candidate_pair *pb = b;
    if (pa->cost < pb->cost) return -1;
    if (pa->cost > pb->cost) return 1;
    return 0;
}

static DWORD st_uf_find(DWORD *parent, DWORD x)
{
    while (parent[x] != x)
    {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

PTOPL_MULTI_EDGE *WINAPI ToplGetSpanningTreeEdgesForVtx(PTOPL_GRAPH_STATE_STRUCT gs,
                                                        void *which_vtx_name,
                                                        PTOPL_COLOR_VERTEX color_vtx,
                                                        DWORD num_color_vtx,
                                                        DWORD *num_st_edges,
                                                        PTOPL_COMPONENTS components)
{
    DWORD *uf_parent = NULL;
    DWORD *color_map = NULL;
    struct candidate_pair *pairs = NULL;
    DWORD pair_count = 0, pair_cap = 0;
    DWORD i, j, k;
    DWORD target_idx = ~0u;
    PTOPL_MULTI_EDGE *result = NULL;
    DWORD res_count = 0, res_cap = 0;

    TRACE("(%p, %p, %p, %lu, %p, %p)\n", gs, which_vtx_name, color_vtx,
          num_color_vtx, num_st_edges, components);

    if (num_st_edges) *num_st_edges = 0;
    if (components)
    {
        components->numComponents = 0;
        components->pComponent = NULL;
    }

    if (!gs || gs->magic != GRAPH_STATE_MAGIC || gs->num_vertices == 0)
        return NULL;

    if (which_vtx_name)
        target_idx = find_vertex_index(gs, which_vtx_name);

    uf_parent = topl_alloc(gs->num_vertices * sizeof(DWORD));
    color_map = topl_calloc(gs->num_vertices * sizeof(DWORD));
    if (!uf_parent || !color_map)
    {
        topl_free(uf_parent);
        topl_free(color_map);
        return NULL;
    }

    for (i = 0; i < gs->num_vertices; i++)
        uf_parent[i] = i;

    for (i = 0; i < num_color_vtx; i++)
    {
        DWORD idx = find_vertex_index(gs, color_vtx[i].name);
        if (idx != ~0u)
            color_map[idx] = color_vtx[i].color;
    }

    /* Expand multi-edges into pairwise candidate edges */
    for (i = 0; i < gs->num_edges; i++)
    {
        PTOPL_MULTI_EDGE e = gs->edges[i];
        if (!e || e->numVertices < 2) continue;

        for (j = 0; j < e->numVertices; j++)
        {
            DWORD u = find_vertex_index(gs, e->vertexNames[j].name);
            if (u == ~0u) continue;
            for (k = j + 1; k < e->numVertices; k++)
            {
                DWORD v = find_vertex_index(gs, e->vertexNames[k].name);
                if (v == ~0u || u == v) continue;

                if (pair_count >= pair_cap)
                {
                    DWORD new_cap = pair_cap ? (pair_cap * 2) : 16;
                    struct candidate_pair *np = topl_realloc(pairs, new_cap * sizeof(*np));
                    if (!np) break;
                    pairs = np;
                    pair_cap = new_cap;
                }
                pairs[pair_count].u = u;
                pairs[pair_count].v = v;
                pairs[pair_count].cost = e->ri.cost;
                pairs[pair_count].edge_type = e->edgeType;
                pairs[pair_count].ri = e->ri;
                pair_count++;
            }
        }
    }

    if (pair_count > 1)
        qsort(pairs, pair_count, sizeof(*pairs), compare_candidate_pair);

    /* Kruskal MST */
    for (i = 0; i < pair_count; i++)
    {
        DWORD ru = st_uf_find(uf_parent, pairs[i].u);
        DWORD rv = st_uf_find(uf_parent, pairs[i].v);
        if (ru != rv)
        {
            uf_parent[ru] = rv;

            if (!which_vtx_name || pairs[i].u == target_idx || pairs[i].v == target_idx)
            {
                size_t sz = sizeof(TOPL_MULTI_EDGE) + sizeof(TOPL_NAME_STRUCT);
                PTOPL_MULTI_EDGE out_edge = topl_calloc(sz);
                if (out_edge)
                {
                    out_edge->numVertices = 2;
                    out_edge->edgeType = pairs[i].edge_type;
                    out_edge->ri = pairs[i].ri;
                    out_edge->fDirectedEdge = FALSE;
                    out_edge->vertexNames[0].name = gs->vertex_names[pairs[i].u];
                    out_edge->vertexNames[1].name = gs->vertex_names[pairs[i].v];

                    if (res_count >= res_cap)
                    {
                        DWORD new_cap = res_cap ? (res_cap * 2) : 8;
                        PTOPL_MULTI_EDGE *nr = topl_realloc(result, new_cap * sizeof(*nr));
                        if (!nr)
                        {
                            topl_free(out_edge);
                            continue;
                        }
                        result = nr;
                        res_cap = new_cap;
                    }
                    result[res_count++] = out_edge;
                }
            }
        }
    }

    /* Populate connected components over colored vertices (or all vertices if none colored) */
    if (components)
    {
        DWORD *comp_root = topl_alloc(gs->num_vertices * sizeof(DWORD));
        DWORD *comp_counts = topl_calloc(gs->num_vertices * sizeof(DWORD));
        DWORD num_comps = 0;

        if (comp_root && comp_counts)
        {
            for (i = 0; i < gs->num_vertices; i++)
            {
                DWORD r;
                if (num_color_vtx > 0 && color_map[i] == COLOR_WHITE) continue;
                r = st_uf_find(uf_parent, i);
                for (j = 0; j < num_comps; j++)
                    if (comp_root[j] == r) break;
                if (j == num_comps)
                    comp_root[num_comps++] = r;
                comp_counts[j]++;
            }

            if (num_comps > 0)
            {
                components->pComponent = topl_calloc(num_comps * sizeof(TOPL_COMPONENT));
                if (components->pComponent)
                {
                    components->numComponents = num_comps;
                    for (j = 0; j < num_comps; j++)
                    {
                        DWORD idx = 0;
                        components->pComponent[j].vertexNames =
                            topl_alloc(comp_counts[j] * sizeof(void *));
                        if (!components->pComponent[j].vertexNames) continue;
                        for (i = 0; i < gs->num_vertices; i++)
                        {
                            if (num_color_vtx > 0 && color_map[i] == COLOR_WHITE) continue;
                            if (st_uf_find(uf_parent, i) == comp_root[j])
                                components->pComponent[j].vertexNames[idx++] = gs->vertex_names[i];
                        }
                        components->pComponent[j].numVertices = idx;
                    }
                }
            }
        }
        topl_free(comp_root);
        topl_free(comp_counts);
    }

    topl_free(pairs);
    topl_free(uf_parent);
    topl_free(color_map);

    if (num_st_edges) *num_st_edges = res_count;
    return result;
}

void WINAPI ToplDeleteSpanningTreeEdges(PTOPL_MULTI_EDGE *st_edge_list, DWORD num_st_edges)
{
    DWORD i;
    TRACE("(%p, %lu)\n", st_edge_list, num_st_edges);
    if (!st_edge_list) return;
    for (i = 0; i < num_st_edges; i++)
        topl_free(st_edge_list[i]);
    topl_free(st_edge_list);
}

void WINAPI ToplDeleteComponents(PTOPL_COMPONENTS components)
{
    DWORD i;
    TRACE("(%p)\n", components);
    if (!components) return;
    if (components->pComponent)
    {
        for (i = 0; i < components->numComponents; i++)
            topl_free(components->pComponent[i].vertexNames);
        topl_free(components->pComponent);
        components->pComponent = NULL;
    }
    components->numComponents = 0;
}

void WINAPI ToplDeleteGraphState(PTOPL_GRAPH_STATE_STRUCT gs)
{
    DWORD i;
    TRACE("(%p)\n", gs);
    if (!gs || gs->magic != GRAPH_STATE_MAGIC) return;

    for (i = 0; i < gs->num_edges; i++)
        topl_free(gs->edges[i]);
    topl_free(gs->edges);

    for (i = 0; i < gs->num_edge_sets; i++)
    {
        if (gs->edge_sets[i])
        {
            topl_free(gs->edge_sets[i]->multiEdgeList);
            topl_free(gs->edge_sets[i]);
        }
    }
    topl_free(gs->edge_sets);
    topl_free(gs->vertex_names);
    gs->magic = 0;
    topl_free(gs);
}
