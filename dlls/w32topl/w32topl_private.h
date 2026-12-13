/*
 * Active Directory Topology Generator Library (w32topl.dll)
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

#ifndef __W32TOPL_PRIVATE_H
#define __W32TOPL_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"

#include "wine/debug.h"

/* Exception codes */
#define TOPL_EX_PREFIX                    0xE0000000
#define TOPL_EX_OUT_OF_MEMORY             (TOPL_EX_PREFIX | 0x02)
#define TOPL_EX_WRONG_OBJECT              (TOPL_EX_PREFIX | 0x04)
#define TOPL_EX_INVALID_EDGE              (TOPL_EX_PREFIX | 0x08)
#define TOPL_EX_INVALID_VERTEX            (TOPL_EX_PREFIX | 0x10)
#define TOPL_EX_INVALID_ITERATOR          (TOPL_EX_PREFIX | 0x20)
#define TOPL_EX_INVALID_GRAPH             (TOPL_EX_PREFIX | 0x40)
#define TOPL_EX_SCHEDULE_ERROR            (TOPL_EX_PREFIX | 101)
#define TOPL_EX_CACHE_ERROR               (TOPL_EX_PREFIX | 102)
#define TOPL_EX_NEVER_SCHEDULE            (TOPL_EX_PREFIX | 103)
#define TOPL_EX_INVALID_SCHEDULE          (TOPL_EX_PREFIX | 104)
#define TOPL_EX_NULL_POINTER              (TOPL_EX_PREFIX | 201)
#define TOPL_EX_GRAPH_STATE_ERROR         (TOPL_EX_PREFIX | 202)
#define TOPL_EX_COLOR_VTX_ERROR           (TOPL_EX_PREFIX | 203)
#define TOPL_EX_ADD_EDGE_AFTER_SET        (TOPL_EX_PREFIX | 204)
#define TOPL_EX_TOO_FEW_VTX               (TOPL_EX_PREFIX | 205)
#define TOPL_EX_TOO_FEW_EDGES             (TOPL_EX_PREFIX | 206)
#define TOPL_EX_NONINTERSECTING_SCHEDULES (TOPL_EX_PREFIX | 207)
#define TOPL_EX_INVALID_EDGE_SET          (TOPL_EX_PREFIX | 208)

typedef enum
{
    eEdge = 1,
    eVertex,
    eGraph,
    eList,
    eIterator,
    eHeap
} TOPL_OBJECT_TYPE;

/* Allocator callbacks */
typedef void *(WINAPI *TOPL_ALLOC_FUNC)(DWORD);
typedef void *(WINAPI *TOPL_REALLOC_FUNC)(void *, DWORD);
typedef void  (WINAPI *TOPL_FREE_FUNC)(void *);

void *topl_alloc(size_t size);
void *topl_calloc(size_t size);
void *topl_realloc(void *ptr, size_t size);
void  topl_free(void *ptr);

/* Singly-linked list & iterator */
typedef struct _TOPL_LIST_ELEMENT
{
    TOPL_OBJECT_TYPE ObjectType;
    struct _TOPL_LIST_ELEMENT *next;
} TOPL_LIST_ELEMENT, *PTOPL_LIST_ELEMENT;

typedef struct _TOPL_LIST
{
    TOPL_OBJECT_TYPE ObjectType;
    PTOPL_LIST_ELEMENT head;
    DWORD count;
} TOPL_LIST_STRUCT, *PTOPL_LIST_STRUCT;

typedef struct _TOPL_ITERATOR
{
    TOPL_OBJECT_TYPE ObjectType;
    PTOPL_LIST_ELEMENT current;
} TOPL_ITERATOR_STRUCT, *PTOPL_ITERATOR_STRUCT;

typedef void *TOPL_LIST;
typedef void *TOPL_ITERATOR;
typedef void *TOPL_EDGE;
typedef void *TOPL_VERTEX;
typedef void *TOPL_GRAPH;

/* Legacy Vertex, Edge, Graph */
typedef struct _TOPL_VERTEX_STRUCT TOPL_VERTEX_STRUCT, *PTOPL_VERTEX_STRUCT;
typedef struct _TOPL_EDGE_STRUCT TOPL_EDGE_STRUCT, *PTOPL_EDGE_STRUCT;

struct _TOPL_EDGE_STRUCT
{
    TOPL_OBJECT_TYPE ObjectType;
    PTOPL_LIST_ELEMENT next;
    PTOPL_VERTEX_STRUCT from;
    PTOPL_VERTEX_STRUCT to;
    DWORD weight;
    BOOL associated;
};

struct _TOPL_VERTEX_STRUCT
{
    TOPL_OBJECT_TYPE ObjectType;
    PTOPL_LIST_ELEMENT next;
    DWORD id;
    PTOPL_VERTEX_STRUCT parent;
    PTOPL_EDGE_STRUCT *in_edges;
    DWORD in_count;
    DWORD in_cap;
    PTOPL_EDGE_STRUCT *out_edges;
    DWORD out_count;
    DWORD out_cap;
    void *user_data;
};

typedef struct _TOPL_GRAPH_STRUCT
{
    TOPL_OBJECT_TYPE ObjectType;
    PTOPL_LIST_ELEMENT next;
    PTOPL_LIST_STRUCT vertices;
} TOPL_GRAPH_STRUCT, *PTOPL_GRAPH_STRUCT;

/* Schedule structures */
#define SCHEDULE_INTERVAL        0
#define SCHEDULE_DATA_ENTRIES    168
#define SCHEDULE_SLOTS_PER_HOUR  4
#define SCHEDULE_TOTAL_SLOTS     (SCHEDULE_DATA_ENTRIES * SCHEDULE_SLOTS_PER_HOUR)
#define SCHEDULE_MINUTES_PER_SLOT 15

typedef struct _SCHEDULE_HEADER
{
    ULONG Type;
    ULONG Offset;
} SCHEDULE_HEADER, *PSCHEDULE_HEADER;

typedef struct _SCHEDULE
{
    ULONG Size;
    ULONG Bandwidth;
    ULONG NumberOfSchedules;
    SCHEDULE_HEADER Schedules[1];
} SCHEDULE, *PSCHEDULE;

typedef struct _TOPL_SCHEDULE_STRUCT
{
    DWORD magic;
    DWORD ref_count;
    struct _TOPL_SCHEDULE_STRUCT *next;
    BYTE data[SCHEDULE_DATA_ENTRIES];
    SCHEDULE *export_buf;
} TOPL_SCHEDULE_STRUCT, *PTOPL_SCHEDULE_STRUCT;

typedef struct _TOPL_SCHEDULE_CACHE_STRUCT
{
    DWORD magic;
    TOPL_SCHEDULE_STRUCT *head;
    TOPL_SCHEDULE_STRUCT *always_sched;
    DWORD num_entries;
} TOPL_SCHEDULE_CACHE_STRUCT, *PTOPL_SCHEDULE_CACHE_STRUCT;

typedef void *TOPL_SCHEDULE;
typedef void *TOPL_SCHEDULE_CACHE;

/* Spanning-tree graph state structures */
typedef int (WINAPI *TOPL_COMPARISON_FUNC)(const void *a, const void *b);

typedef struct _TOPL_REPL_INFO
{
    DWORD cost;
    DWORD repIntvl;
    DWORD options;
    TOPL_SCHEDULE schedule;
} TOPL_REPL_INFO, *PTOPL_REPL_INFO;

typedef struct _TOPL_NAME_STRUCT
{
    void *name;
    DWORD reserved1;
    DWORD reserved2;
} TOPL_NAME_STRUCT, *PTOPL_NAME_STRUCT;

typedef struct _TOPL_MULTI_EDGE
{
    DWORD numVertices;
    DWORD edgeType;
    TOPL_REPL_INFO ri;
    BOOLEAN fDirectedEdge;
    TOPL_NAME_STRUCT vertexNames[1];
} TOPL_MULTI_EDGE, *PTOPL_MULTI_EDGE;

typedef struct _TOPL_MULTI_EDGE_SET
{
    DWORD numMultiEdges;
    PTOPL_MULTI_EDGE *multiEdgeList;
} TOPL_MULTI_EDGE_SET, *PTOPL_MULTI_EDGE_SET;

#define COLOR_WHITE 0
#define COLOR_RED   1
#define COLOR_BLACK 2

typedef struct _TOPL_COLOR_VERTEX
{
    void *name;
    DWORD color;
    DWORD acceptRedRed;
    DWORD acceptBlack;
} TOPL_COLOR_VERTEX, *PTOPL_COLOR_VERTEX;

typedef struct _TOPL_COMPONENT
{
    DWORD numVertices;
    void **vertexNames;
} TOPL_COMPONENT, *PTOPL_COMPONENT;

typedef struct _TOPL_COMPONENTS
{
    DWORD numComponents;
    PTOPL_COMPONENT pComponent;
} TOPL_COMPONENTS, *PTOPL_COMPONENTS;

/* Shared exported functions referenced across translation units */
TOPL_LIST WINAPI ToplListCreate(void);
void WINAPI ToplListFree(TOPL_LIST list, BOOLEAN recursive);
void WINAPI ToplListSetIter(TOPL_LIST list, TOPL_ITERATOR iter);
DWORD WINAPI ToplListNumberOfElements(TOPL_LIST list);
void WINAPI ToplListAddElem(TOPL_LIST list, void *elem);
void *WINAPI ToplListRemoveElem(TOPL_LIST list, void *elem);

TOPL_EDGE WINAPI ToplEdgeCreate(void);
void WINAPI ToplEdgeDestroy(TOPL_EDGE edge);
void WINAPI ToplEdgeFree(TOPL_EDGE edge);
void WINAPI ToplEdgeSetFromVertex(TOPL_EDGE edge, TOPL_VERTEX vtx);
void WINAPI ToplEdgeSetToVertex(TOPL_EDGE edge, TOPL_VERTEX vtx);
void WINAPI ToplEdgeAssociate(TOPL_EDGE edge);
void WINAPI ToplEdgeDisassociate(TOPL_EDGE edge);
void WINAPI ToplVertexDestroy(TOPL_VERTEX vtx);
void WINAPI ToplVertexFree(TOPL_VERTEX vtx);

TOPL_SCHEDULE WINAPI ToplGetAlwaysSchedule(TOPL_SCHEDULE_CACHE cache);
TOPL_SCHEDULE WINAPI ToplScheduleMerge(TOPL_SCHEDULE_CACHE cache, TOPL_SCHEDULE s1,
                                       TOPL_SCHEDULE s2, BOOLEAN *is_never);
BOOLEAN WINAPI ToplScheduleValid(TOPL_SCHEDULE sched);

#endif /* __W32TOPL_PRIVATE_H */
