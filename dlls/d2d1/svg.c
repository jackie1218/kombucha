/*
 * Copyright 2025-2026 Jeff Smith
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

#include "d2d1_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(d2d);

struct d2d_svg_attr_entry
{
    struct list entry;
    WCHAR *name;
    WCHAR *str_val;
    D2D1_SVG_ATTRIBUTE_STRING_TYPE str_type;
    BOOL has_pod;
    D2D1_SVG_ATTRIBUTE_POD_TYPE pod_type;
    BYTE pod_val[64];
    UINT32 pod_size;
    IUnknown *obj_val;
};

struct d2d_svg_element
{
    ID2D1SvgElement ID2D1SvgElement_iface;
    LONG refcount;
    ID2D1Factory *factory;
    struct d2d_svg_doc *doc;
    struct d2d_svg_element *parent;
    struct list sibling_entry;
    struct list children;
    struct list attrs;
    WCHAR *tag_name;
    WCHAR *text_val;
    BOOL is_text;
};

static inline struct d2d_svg_doc *impl_from_ID2D1SvgDocument(ID2D1SvgDocument *iface)
{
    return CONTAINING_RECORD(iface, struct d2d_svg_doc, ID2D1SvgDocument_iface);
}

static inline struct d2d_svg_element *impl_from_ID2D1SvgElement(ID2D1SvgElement *iface)
{
    return CONTAINING_RECORD(iface, struct d2d_svg_element, ID2D1SvgElement_iface);
}

static struct d2d_svg_element *d2d_svg_element_create(struct d2d_svg_doc *doc, const WCHAR *tag_name, BOOL is_text);

static void svg_attr_free(struct d2d_svg_attr_entry *a)
{
    free(a->name);
    free(a->str_val);
    if (a->obj_val) IUnknown_Release(a->obj_val);
    free(a);
}

static struct d2d_svg_attr_entry *svg_find_attr(struct d2d_svg_element *elem, const WCHAR *name)
{
    struct d2d_svg_attr_entry *a;
    if (!name) return NULL;
    LIST_FOR_EACH_ENTRY(a, &elem->attrs, struct d2d_svg_attr_entry, entry)
    {
        if (!wcscmp(a->name, name))
            return a;
    }
    return NULL;
}

static struct d2d_svg_attr_entry *svg_get_or_add_attr(struct d2d_svg_element *elem, const WCHAR *name)
{
    struct d2d_svg_attr_entry *a = svg_find_attr(elem, name);
    if (a) return a;
    if (!(a = calloc(1, sizeof(*a)))) return NULL;
    if (!(a->name = wcsdup(name)))
    {
        free(a);
        return NULL;
    }
    list_add_tail(&elem->attrs, &a->entry);
    return a;
}

static void svg_detach_doc_recursive(struct d2d_svg_element *elem)
{
    struct d2d_svg_element *child;
    if (!elem) return;
    elem->doc = NULL;
    LIST_FOR_EACH_ENTRY(child, &elem->children, struct d2d_svg_element, sibling_entry)
        svg_detach_doc_recursive(child);
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_QueryInterface(ID2D1SvgElement *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_ID2D1SvgElement)
            || IsEqualGUID(iid, &IID_ID2D1Resource)
            || IsEqualGUID(iid, &IID_IUnknown))
    {
        ID2D1SvgElement_AddRef(iface);
        *out = iface;
        return S_OK;
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE d2d_svg_elem_AddRef(ID2D1SvgElement *iface)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    return InterlockedIncrement(&elem->refcount);
}

static ULONG STDMETHODCALLTYPE d2d_svg_elem_Release(ID2D1SvgElement *iface)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    ULONG ref = InterlockedDecrement(&elem->refcount);

    if (!ref)
    {
        struct d2d_svg_element *child, *cnext;
        struct d2d_svg_attr_entry *a, *anext;

        LIST_FOR_EACH_ENTRY_SAFE(child, cnext, &elem->children, struct d2d_svg_element, sibling_entry)
        {
            list_remove(&child->sibling_entry);
            child->parent = NULL;
            ID2D1SvgElement_Release(&child->ID2D1SvgElement_iface);
        }
        LIST_FOR_EACH_ENTRY_SAFE(a, anext, &elem->attrs, struct d2d_svg_attr_entry, entry)
        {
            list_remove(&a->entry);
            svg_attr_free(a);
        }
        free(elem->tag_name);
        free(elem->text_val);
        if (elem->factory) ID2D1Factory_Release(elem->factory);
        free(elem);
    }
    return ref;
}

static void STDMETHODCALLTYPE d2d_svg_elem_GetFactory(ID2D1SvgElement *iface, ID2D1Factory **factory)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    if (!factory) return;
    if ((*factory = elem->factory))
        ID2D1Factory_AddRef(*factory);
}

static void STDMETHODCALLTYPE d2d_svg_elem_GetDocument(ID2D1SvgElement *iface, ID2D1SvgDocument **document)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    if (!document) return;
    if (elem->doc)
    {
        *document = &elem->doc->ID2D1SvgDocument_iface;
        ID2D1SvgDocument_AddRef(*document);
    }
    else
        *document = NULL;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_GetTagName(ID2D1SvgElement *iface, WCHAR *name, UINT32 name_count)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    UINT32 len;
    if (!name || !name_count) return E_INVALIDARG;
    if (elem->is_text || !elem->tag_name)
    {
        name[0] = 0;
        return S_OK;
    }
    len = wcslen(elem->tag_name);
    if (len >= name_count) len = name_count - 1;
    memcpy(name, elem->tag_name, len * sizeof(WCHAR));
    name[len] = 0;
    return S_OK;
}

static UINT32 STDMETHODCALLTYPE d2d_svg_elem_GetTagNameLength(ID2D1SvgElement *iface)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    if (elem->is_text || !elem->tag_name) return 0;
    return wcslen(elem->tag_name);
}

static BOOL STDMETHODCALLTYPE d2d_svg_elem_IsTextContent(ID2D1SvgElement *iface)
{
    return impl_from_ID2D1SvgElement(iface)->is_text;
}

static void STDMETHODCALLTYPE d2d_svg_elem_GetParent(ID2D1SvgElement *iface, ID2D1SvgElement **parent)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    if (!parent) return;
    if (elem->parent)
    {
        *parent = &elem->parent->ID2D1SvgElement_iface;
        ID2D1SvgElement_AddRef(*parent);
    }
    else
        *parent = NULL;
}

static BOOL STDMETHODCALLTYPE d2d_svg_elem_HasChildren(ID2D1SvgElement *iface)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    return !list_empty(&elem->children);
}

static void STDMETHODCALLTYPE d2d_svg_elem_GetFirstChild(ID2D1SvgElement *iface, ID2D1SvgElement **child)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct list *head;
    if (!child) return;
    head = list_head(&elem->children);
    if (head)
    {
        struct d2d_svg_element *c = LIST_ENTRY(head, struct d2d_svg_element, sibling_entry);
        *child = &c->ID2D1SvgElement_iface;
        ID2D1SvgElement_AddRef(*child);
    }
    else
        *child = NULL;
}

static void STDMETHODCALLTYPE d2d_svg_elem_GetLastChild(ID2D1SvgElement *iface, ID2D1SvgElement **child)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct list *tail;
    if (!child) return;
    tail = list_tail(&elem->children);
    if (tail)
    {
        struct d2d_svg_element *c = LIST_ENTRY(tail, struct d2d_svg_element, sibling_entry);
        *child = &c->ID2D1SvgElement_iface;
        ID2D1SvgElement_AddRef(*child);
    }
    else
        *child = NULL;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_GetPreviousChild(ID2D1SvgElement *iface,
        ID2D1SvgElement *ref_child, ID2D1SvgElement **prev_child)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_element *ref;
    struct list *prev;

    if (!ref_child || !prev_child) return E_INVALIDARG;
    *prev_child = NULL;
    ref = impl_from_ID2D1SvgElement(ref_child);
    if (ref->parent != elem) return E_INVALIDARG;
    prev = list_prev(&elem->children, &ref->sibling_entry);
    if (prev)
    {
        struct d2d_svg_element *c = LIST_ENTRY(prev, struct d2d_svg_element, sibling_entry);
        *prev_child = &c->ID2D1SvgElement_iface;
        ID2D1SvgElement_AddRef(*prev_child);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_GetNextChild(ID2D1SvgElement *iface,
        ID2D1SvgElement *ref_child, ID2D1SvgElement **next_child)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_element *ref;
    struct list *next;

    if (!ref_child || !next_child) return E_INVALIDARG;
    *next_child = NULL;
    ref = impl_from_ID2D1SvgElement(ref_child);
    if (ref->parent != elem) return E_INVALIDARG;
    next = list_next(&elem->children, &ref->sibling_entry);
    if (next)
    {
        struct d2d_svg_element *c = LIST_ENTRY(next, struct d2d_svg_element, sibling_entry);
        *next_child = &c->ID2D1SvgElement_iface;
        ID2D1SvgElement_AddRef(*next_child);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_InsertChildBefore(ID2D1SvgElement *iface,
        ID2D1SvgElement *new_child, ID2D1SvgElement *ref_child)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_element *nc;

    if (!new_child) return E_INVALIDARG;
    nc = impl_from_ID2D1SvgElement(new_child);
    if (nc->parent) return E_INVALIDARG;
    if (ref_child)
    {
        struct d2d_svg_element *rc = impl_from_ID2D1SvgElement(ref_child);
        if (rc->parent != elem) return E_INVALIDARG;
        list_add_before(&rc->sibling_entry, &nc->sibling_entry);
    }
    else
        list_add_tail(&elem->children, &nc->sibling_entry);
    nc->parent = elem;
    ID2D1SvgElement_AddRef(new_child);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_AppendChild(ID2D1SvgElement *iface, ID2D1SvgElement *new_child)
{
    return d2d_svg_elem_InsertChildBefore(iface, new_child, NULL);
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_ReplaceChild(ID2D1SvgElement *iface,
        ID2D1SvgElement *new_child, ID2D1SvgElement *old_child)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_element *nc, *oc;

    if (!new_child || !old_child) return E_INVALIDARG;
    nc = impl_from_ID2D1SvgElement(new_child);
    oc = impl_from_ID2D1SvgElement(old_child);
    if (oc->parent != elem || nc->parent) return E_INVALIDARG;

    list_add_before(&oc->sibling_entry, &nc->sibling_entry);
    list_remove(&oc->sibling_entry);
    oc->parent = NULL;
    nc->parent = elem;
    ID2D1SvgElement_AddRef(new_child);
    ID2D1SvgElement_Release(old_child);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_RemoveChild(ID2D1SvgElement *iface, ID2D1SvgElement *old_child)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_element *oc;

    if (!old_child) return E_INVALIDARG;
    oc = impl_from_ID2D1SvgElement(old_child);
    if (oc->parent != elem) return E_INVALIDARG;

    list_remove(&oc->sibling_entry);
    oc->parent = NULL;
    ID2D1SvgElement_Release(old_child);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_CreateChild(ID2D1SvgElement *iface,
        const WCHAR *tag_name, ID2D1SvgElement **new_child)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_element *child;

    if (!tag_name || !new_child) return E_INVALIDARG;
    *new_child = NULL;
    if (!(child = d2d_svg_element_create(elem->doc, tag_name, FALSE)))
        return E_OUTOFMEMORY;

    list_add_tail(&elem->children, &child->sibling_entry);
    child->parent = elem;
    /* One ref owned by parent, one ref returned to caller */
    ID2D1SvgElement_AddRef(&child->ID2D1SvgElement_iface);
    *new_child = &child->ID2D1SvgElement_iface;
    return S_OK;
}

static BOOL STDMETHODCALLTYPE d2d_svg_elem_IsAttributeSpecified(ID2D1SvgElement *iface,
        const WCHAR *name, BOOL *inherited)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    if (inherited) *inherited = FALSE;
    return svg_find_attr(elem, name) != NULL;
}

static UINT32 STDMETHODCALLTYPE d2d_svg_elem_GetSpecifiedAttributeCount(ID2D1SvgElement *iface)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    return list_count(&elem->attrs);
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_GetSpecifiedAttributeName(ID2D1SvgElement *iface,
        UINT32 index, WCHAR *name, UINT32 name_count, BOOL *inherited)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_attr_entry *a;
    UINT32 i = 0, len;

    if (!name || !name_count) return E_INVALIDARG;
    if (inherited) *inherited = FALSE;
    LIST_FOR_EACH_ENTRY(a, &elem->attrs, struct d2d_svg_attr_entry, entry)
    {
        if (i++ == index)
        {
            len = wcslen(a->name);
            if (len >= name_count) len = name_count - 1;
            memcpy(name, a->name, len * sizeof(WCHAR));
            name[len] = 0;
            return S_OK;
        }
    }
    return E_INVALIDARG;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_GetSpecifiedAttributeNameLength(ID2D1SvgElement *iface,
        UINT32 index, UINT32 *name_length, BOOL *inherited)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_attr_entry *a;
    UINT32 i = 0;

    if (!name_length) return E_INVALIDARG;
    if (inherited) *inherited = FALSE;
    LIST_FOR_EACH_ENTRY(a, &elem->attrs, struct d2d_svg_attr_entry, entry)
    {
        if (i++ == index)
        {
            *name_length = wcslen(a->name);
            return S_OK;
        }
    }
    return E_INVALIDARG;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_RemoveAttribute(ID2D1SvgElement *iface, const WCHAR *name)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_attr_entry *a = svg_find_attr(elem, name);
    if (!a) return S_OK;
    list_remove(&a->entry);
    svg_attr_free(a);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_SetTextValue(ID2D1SvgElement *iface,
        const WCHAR *text, UINT32 text_count)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    WCHAR *copy = malloc((text_count + 1) * sizeof(WCHAR));
    if (!copy) return E_OUTOFMEMORY;
    if (text && text_count) memcpy(copy, text, text_count * sizeof(WCHAR));
    copy[text_count] = 0;
    free(elem->text_val);
    elem->text_val = copy;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_GetTextValue(ID2D1SvgElement *iface,
        WCHAR *text, UINT32 text_count)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    UINT32 len;
    if (!text || !text_count) return E_INVALIDARG;
    if (!elem->text_val) { text[0] = 0; return S_OK; }
    len = wcslen(elem->text_val);
    if (len >= text_count) len = text_count - 1;
    memcpy(text, elem->text_val, len * sizeof(WCHAR));
    text[len] = 0;
    return S_OK;
}

static UINT32 STDMETHODCALLTYPE d2d_svg_elem_GetTextValueLength(ID2D1SvgElement *iface)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    return elem->text_val ? wcslen(elem->text_val) : 0;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_SetAttributeValue_Obj(ID2D1SvgElement *iface,
        const WCHAR *name, ID2D1SvgAttribute *value)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_attr_entry *a;
    if (!name) return E_INVALIDARG;
    if (!(a = svg_get_or_add_attr(elem, name))) return E_OUTOFMEMORY;
    if (a->obj_val) IUnknown_Release(a->obj_val);
    a->obj_val = (IUnknown *)value;
    if (a->obj_val) IUnknown_AddRef(a->obj_val);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_SetAttributeValue_Pod(ID2D1SvgElement *iface,
        const WCHAR *name, D2D1_SVG_ATTRIBUTE_POD_TYPE type, const void *value, UINT32 value_size)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_attr_entry *a;
    if (!name || !value || value_size > sizeof(a->pod_val)) return E_INVALIDARG;
    if (!(a = svg_get_or_add_attr(elem, name))) return E_OUTOFMEMORY;
    a->has_pod = TRUE;
    a->pod_type = type;
    a->pod_size = value_size;
    memcpy(a->pod_val, value, value_size);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_SetAttributeValue_Str(ID2D1SvgElement *iface,
        const WCHAR *name, D2D1_SVG_ATTRIBUTE_STRING_TYPE type, const WCHAR *value)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_attr_entry *a;
    WCHAR *copy;
    if (!name || !value) return E_INVALIDARG;
    if (!(a = svg_get_or_add_attr(elem, name))) return E_OUTOFMEMORY;
    if (!(copy = wcsdup(value))) return E_OUTOFMEMORY;
    free(a->str_val);
    a->str_val = copy;
    a->str_type = type;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_GetAttributeValue_Obj(ID2D1SvgElement *iface,
        const WCHAR *name, REFIID riid, void **value)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_attr_entry *a = svg_find_attr(elem, name);
    if (!value) return E_POINTER;
    *value = NULL;
    if (!a || !a->obj_val) return D2DERR_INVALID_PROPERTY;
    return IUnknown_QueryInterface(a->obj_val, riid, value);
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_GetAttributeValue_Pod(ID2D1SvgElement *iface,
        const WCHAR *name, D2D1_SVG_ATTRIBUTE_POD_TYPE type, void *value, UINT32 value_size)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_attr_entry *a = svg_find_attr(elem, name);
    if (!value) return E_POINTER;
    if (a && a->has_pod && a->pod_size == value_size)
    {
        memcpy(value, a->pod_val, value_size);
        return S_OK;
    }
    if (a && a->str_val && type == D2D1_SVG_ATTRIBUTE_POD_TYPE_LENGTH && value_size == sizeof(D2D1_SVG_LENGTH))
    {
        D2D1_SVG_LENGTH *len = value;
        WCHAR *end = NULL;
        len->value = wcstof(a->str_val, &end);
        len->units = (end && *end == '%') ? D2D1_SVG_LENGTH_UNITS_PERCENTAGE : D2D1_SVG_LENGTH_UNITS_NUMBER;
        return S_OK;
    }
    if (a && a->str_val && type == D2D1_SVG_ATTRIBUTE_POD_TYPE_FLOAT && value_size == sizeof(float))
    {
        *(float *)value = wcstof(a->str_val, NULL);
        return S_OK;
    }
    if (a && a->str_val && type == D2D1_SVG_ATTRIBUTE_POD_TYPE_VIEWBOX && value_size == 4 * sizeof(float))
    {
        float *vb = value;
        const WCHAR *p = a->str_val;
        int k;
        memset(vb, 0, 4 * sizeof(float));
        for (k = 0; k < 4 && *p; k++)
        {
            WCHAR *end = NULL;
            while (*p == ' ' || *p == ',' || *p == '\t') p++;
            vb[k] = wcstof(p, &end);
            if (end == p) break;
            p = end;
        }
        return S_OK;
    }
    memset(value, 0, value_size);
    return a ? S_OK : D2DERR_INVALID_PROPERTY;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_GetAttributeValue_Str(ID2D1SvgElement *iface,
        const WCHAR *name, D2D1_SVG_ATTRIBUTE_STRING_TYPE type, WCHAR *value, UINT32 value_count)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_attr_entry *a = svg_find_attr(elem, name);
    UINT32 len;
    if (!value || !value_count) return E_INVALIDARG;
    if (!a || !a->str_val) { value[0] = 0; return D2DERR_INVALID_PROPERTY; }
    len = wcslen(a->str_val);
    if (len >= value_count) len = value_count - 1;
    memcpy(value, a->str_val, len * sizeof(WCHAR));
    value[len] = 0;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_elem_GetAttributeValueLength(ID2D1SvgElement *iface,
        const WCHAR *name, D2D1_SVG_ATTRIBUTE_STRING_TYPE type, UINT32 *value_length)
{
    struct d2d_svg_element *elem = impl_from_ID2D1SvgElement(iface);
    struct d2d_svg_attr_entry *a = svg_find_attr(elem, name);
    if (!value_length) return E_INVALIDARG;
    if (!a || !a->str_val) { *value_length = 0; return D2DERR_INVALID_PROPERTY; }
    *value_length = wcslen(a->str_val);
    return S_OK;
}

static const struct ID2D1SvgElementVtbl d2d_svg_elem_vtbl =
{
    d2d_svg_elem_QueryInterface,
    d2d_svg_elem_AddRef,
    d2d_svg_elem_Release,
    d2d_svg_elem_GetFactory,
    d2d_svg_elem_GetDocument,
    d2d_svg_elem_GetTagName,
    d2d_svg_elem_GetTagNameLength,
    d2d_svg_elem_IsTextContent,
    d2d_svg_elem_GetParent,
    d2d_svg_elem_HasChildren,
    d2d_svg_elem_GetFirstChild,
    d2d_svg_elem_GetLastChild,
    d2d_svg_elem_GetPreviousChild,
    d2d_svg_elem_GetNextChild,
    d2d_svg_elem_InsertChildBefore,
    d2d_svg_elem_AppendChild,
    d2d_svg_elem_ReplaceChild,
    d2d_svg_elem_RemoveChild,
    d2d_svg_elem_CreateChild,
    d2d_svg_elem_IsAttributeSpecified,
    d2d_svg_elem_GetSpecifiedAttributeCount,
    d2d_svg_elem_GetSpecifiedAttributeName,
    d2d_svg_elem_GetSpecifiedAttributeNameLength,
    d2d_svg_elem_RemoveAttribute,
    d2d_svg_elem_SetTextValue,
    d2d_svg_elem_GetTextValue,
    d2d_svg_elem_GetTextValueLength,
    d2d_svg_elem_SetAttributeValue_Obj,
    d2d_svg_elem_SetAttributeValue_Pod,
    d2d_svg_elem_SetAttributeValue_Str,
    d2d_svg_elem_GetAttributeValue_Obj,
    d2d_svg_elem_GetAttributeValue_Pod,
    d2d_svg_elem_GetAttributeValue_Str,
    d2d_svg_elem_GetAttributeValueLength,
};

static struct d2d_svg_element *d2d_svg_element_create(struct d2d_svg_doc *doc, const WCHAR *tag_name, BOOL is_text)
{
    struct d2d_svg_element *elem;

    if (!(elem = calloc(1, sizeof(*elem))))
        return NULL;
    elem->ID2D1SvgElement_iface.lpVtbl = &d2d_svg_elem_vtbl;
    elem->refcount = 1;
    elem->doc = doc;
    if (doc && doc->factory)
        ID2D1Factory_AddRef(elem->factory = doc->factory);
    elem->is_text = is_text;
    if (tag_name && !(elem->tag_name = wcsdup(tag_name)))
    {
        if (elem->factory) ID2D1Factory_Release(elem->factory);
        free(elem);
        return NULL;
    }
    list_init(&elem->children);
    list_init(&elem->attrs);
    return elem;
}

/* Minimal clean-room XML parser for SVG streams */
static struct d2d_svg_element *svg_parse_xml_stream(struct d2d_svg_doc *doc, IStream *stream)
{
    BYTE *buf = NULL;
    SIZE_T cap = 4096, len = 0;
    WCHAR *wxml = NULL;
    int wlen;
    const WCHAR *p, *end;
    struct d2d_svg_element *root = NULL, *cur = NULL;

    if (!stream) return NULL;
    if (!(buf = malloc(cap))) return NULL;
    for (;;)
    {
        ULONG got = 0;
        HRESULT hr;
        if (len + 1024 > cap)
        {
            BYTE *nb = realloc(buf, cap * 2);
            if (!nb) { free(buf); return NULL; }
            buf = nb;
            cap *= 2;
            if (cap > 16 * 1024 * 1024) break;
        }
        hr = IStream_Read(stream, buf + len, cap - len, &got);
        len += got;
        if (FAILED(hr) || got == 0) break;
    }
    if (!len) { free(buf); return NULL; }

    /* Handle UTF-16LE BOM or UTF-8 */
    if (len >= 2 && buf[0] == 0xff && buf[1] == 0xfe)
    {
        wlen = (int)((len - 2) / 2);
        if ((wxml = malloc((wlen + 1) * sizeof(WCHAR))))
        {
            memcpy(wxml, buf + 2, wlen * sizeof(WCHAR));
            wxml[wlen] = 0;
        }
    }
    else
    {
        SIZE_T skip = (len >= 3 && buf[0] == 0xef && buf[1] == 0xbb && buf[2] == 0xbf) ? 3 : 0;
        wlen = MultiByteToWideChar(CP_UTF8, 0, (const char *)(buf + skip), (int)(len - skip), NULL, 0);
        if (wlen > 0 && (wxml = malloc((wlen + 1) * sizeof(WCHAR))))
        {
            MultiByteToWideChar(CP_UTF8, 0, (const char *)(buf + skip), (int)(len - skip), wxml, wlen);
            wxml[wlen] = 0;
        }
    }
    free(buf);
    if (!wxml) return NULL;

    p = wxml;
    end = wxml + wlen;
    while (p < end)
    {
        const WCHAR *lt = wcschr(p, '<');
        if (!lt) break;
        p = lt + 1;
        if (p >= end) break;
        if (*p == '?' || *p == '!')
        {
            if (p + 2 < end && p[0] == '!' && p[1] == '-' && p[2] == '-')
            {
                const WCHAR *ce = wcsstr(p + 3, L"-->");
                p = ce ? ce + 3 : end;
            }
            else
            {
                const WCHAR *gt = wcschr(p, '>');
                p = gt ? gt + 1 : end;
            }
            continue;
        }
        if (*p == '/')
        {
            const WCHAR *gt = wcschr(p, '>');
            if (cur && cur->parent) cur = cur->parent;
            p = gt ? gt + 1 : end;
            continue;
        }
        /* Opening tag */
        {
            const WCHAR *ts = p;
            WCHAR tag[128];
            SIZE_T tlen;
            struct d2d_svg_element *el;
            BOOL self_close = FALSE;

            while (p < end && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' && *p != '/' && *p != '>')
                p++;
            tlen = min((SIZE_T)(p - ts), ARRAY_SIZE(tag) - 1);
            memcpy(tag, ts, tlen * sizeof(WCHAR));
            tag[tlen] = 0;

            el = d2d_svg_element_create(doc, tag, FALSE);
            if (!el) break;

            /* Parse attributes */
            while (p < end)
            {
                const WCHAR *as, *ae, *vs, *ve;
                WCHAR quote;
                while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
                if (p >= end) break;
                if (*p == '/') { self_close = TRUE; p++; if (p < end && *p == '>') p++; break; }
                if (*p == '>') { p++; break; }

                as = p;
                while (p < end && *p != '=' && *p != ' ' && *p != '\t' && *p != '>' && *p != '/') p++;
                ae = p;
                while (p < end && (*p == ' ' || *p == '\t')) p++;
                if (p >= end || *p != '=') continue;
                p++;
                while (p < end && (*p == ' ' || *p == '\t')) p++;
                if (p >= end || (*p != '"' && *p != '\'')) continue;
                quote = *p++;
                vs = p;
                while (p < end && *p != quote) p++;
                ve = p;
                if (p < end) p++;

                if (ae > as)
                {
                    WCHAR aname[128];
                    SIZE_T alen = min((SIZE_T)(ae - as), ARRAY_SIZE(aname) - 1);
                    WCHAR *aval = malloc((ve - vs + 1) * sizeof(WCHAR));
                    memcpy(aname, as, alen * sizeof(WCHAR));
                    aname[alen] = 0;
                    if (aval)
                    {
                        memcpy(aval, vs, (ve - vs) * sizeof(WCHAR));
                        aval[ve - vs] = 0;
                        d2d_svg_elem_SetAttributeValue_Str(&el->ID2D1SvgElement_iface, aname,
                                !wcscmp(aname, L"id") ? D2D1_SVG_ATTRIBUTE_STRING_TYPE_ID : D2D1_SVG_ATTRIBUTE_STRING_TYPE_SVG,
                                aval);
                        free(aval);
                    }
                }
            }

            if (!root)
            {
                root = el;
                if (!self_close) cur = el;
            }
            else if (cur)
            {
                list_add_tail(&cur->children, &el->sibling_entry);
                el->parent = cur;
                if (!self_close) cur = el;
            }
            else
                ID2D1SvgElement_Release(&el->ID2D1SvgElement_iface);
        }
    }

    free(wxml);
    return root;
}

static struct d2d_svg_element *svg_find_by_id_recursive(struct d2d_svg_element *elem, const WCHAR *id)
{
    struct d2d_svg_attr_entry *a;
    struct d2d_svg_element *child, *found;

    if (!elem || !id) return NULL;
    a = svg_find_attr(elem, L"id");
    if (a && a->str_val && !wcscmp(a->str_val, id))
        return elem;
    LIST_FOR_EACH_ENTRY(child, &elem->children, struct d2d_svg_element, sibling_entry)
    {
        if ((found = svg_find_by_id_recursive(child, id)))
            return found;
    }
    return NULL;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_doc_QueryInterface(ID2D1SvgDocument *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_ID2D1SvgDocument)
            || IsEqualGUID(iid, &IID_ID2D1Resource)
            || IsEqualGUID(iid, &IID_IUnknown))
    {
        ID2D1SvgDocument_AddRef(iface);
        *out = iface;
        return S_OK;
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE d2d_svg_doc_AddRef(ID2D1SvgDocument *iface)
{
    struct d2d_svg_doc *doc = impl_from_ID2D1SvgDocument(iface);
    ULONG refcount = InterlockedIncrement(&doc->refcount);

    TRACE("%p increasing refcount to %lu.\n", iface, refcount);

    return refcount;
}

static ULONG STDMETHODCALLTYPE d2d_svg_doc_Release(ID2D1SvgDocument *iface)
{
    struct d2d_svg_doc *doc = impl_from_ID2D1SvgDocument(iface);
    ULONG refcount = InterlockedDecrement(&doc->refcount);

    TRACE("%p decreasing refcount to %lu.\n", iface, refcount);

    if (!refcount)
    {
        if (doc->root)
        {
            svg_detach_doc_recursive(impl_from_ID2D1SvgElement(doc->root));
            ID2D1SvgElement_Release(doc->root);
            doc->root = NULL;
        }
        ID2D1Factory_Release(doc->factory);
        free(doc);
    }

    return refcount;
}

static void STDMETHODCALLTYPE d2d_svg_doc_GetFactory(ID2D1SvgDocument *iface, ID2D1Factory **factory)
{
    struct d2d_svg_doc *doc = impl_from_ID2D1SvgDocument(iface);

    TRACE("iface %p, factory %p.\n", iface, factory);

    ID2D1Factory_AddRef(*factory = doc->factory);
}

static HRESULT STDMETHODCALLTYPE d2d_svg_doc_SetViewportSize(ID2D1SvgDocument *iface, D2D1_SIZE_F size)
{
    struct d2d_svg_doc *doc = impl_from_ID2D1SvgDocument(iface);

    TRACE("iface %p, size {%f, %f}.\n", iface, size.width, size.height);

    if (size.width <= 0.0 || size.height <= 0.0)
        return E_INVALIDARG;

    doc->viewport_size = size;
    return S_OK;
}

static D2D1_SIZE_F * STDMETHODCALLTYPE d2d_svg_doc_GetViewportSize(ID2D1SvgDocument *iface, D2D1_SIZE_F *size)
{
    struct d2d_svg_doc *doc = impl_from_ID2D1SvgDocument(iface);

    TRACE("iface %p, size %p.\n", iface, size);

    *size = doc->viewport_size;
    return size;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_doc_SetRoot(ID2D1SvgDocument *iface, ID2D1SvgElement *root)
{
    struct d2d_svg_doc *doc = impl_from_ID2D1SvgDocument(iface);

    TRACE("iface %p, root %p.\n", iface, root);

    if (root)
    {
        struct d2d_svg_element *el = impl_from_ID2D1SvgElement(root);
        if (el->parent) return E_INVALIDARG;
        ID2D1SvgElement_AddRef(root);
    }
    if (doc->root)
        ID2D1SvgElement_Release(doc->root);
    doc->root = root;
    return S_OK;
}

static void STDMETHODCALLTYPE d2d_svg_doc_GetRoot(ID2D1SvgDocument *iface, ID2D1SvgElement **root)
{
    struct d2d_svg_doc *doc = impl_from_ID2D1SvgDocument(iface);

    TRACE("iface %p, root %p.\n", iface, root);

    if (!root) return;
    if ((*root = doc->root))
        ID2D1SvgElement_AddRef(*root);
}

static HRESULT STDMETHODCALLTYPE d2d_svg_doc_FindElementById(ID2D1SvgDocument *iface, const WCHAR *id,
        ID2D1SvgElement **element)
{
    struct d2d_svg_doc *doc = impl_from_ID2D1SvgDocument(iface);
    struct d2d_svg_element *found = NULL;

    TRACE("iface %p, id %s, element %p.\n", iface, debugstr_w(id), element);

    if (!element) return E_POINTER;
    *element = NULL;
    if (!id || !doc->root) return S_OK;
    if ((found = svg_find_by_id_recursive(impl_from_ID2D1SvgElement(doc->root), id)))
    {
        *element = &found->ID2D1SvgElement_iface;
        ID2D1SvgElement_AddRef(*element);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_doc_Serialize(ID2D1SvgDocument *iface, IStream *output_xml_stream,
        ID2D1SvgElement *subtree)
{
    FIXME("iface %p, output_xml_stream %p, subtree %p stub!\n", iface, output_xml_stream, subtree);

    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_doc_Deserialize(ID2D1SvgDocument *iface, IStream *input_xml_stream,
        ID2D1SvgElement **subtree)
{
    struct d2d_svg_doc *doc = impl_from_ID2D1SvgDocument(iface);
    struct d2d_svg_element *el;

    TRACE("iface %p, input_xml_stream %p, subtree %p.\n", iface, input_xml_stream, subtree);

    if (!input_xml_stream || !subtree) return E_INVALIDARG;
    *subtree = NULL;
    if (!(el = svg_parse_xml_stream(doc, input_xml_stream)))
        el = d2d_svg_element_create(doc, L"g", FALSE);
    if (!el) return E_OUTOFMEMORY;
    *subtree = &el->ID2D1SvgElement_iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_doc_CreatePaint(ID2D1SvgDocument *iface, D2D1_SVG_PAINT_TYPE paint_type,
        const D2D1_COLOR_F *color, const WCHAR *id, ID2D1SvgPaint **paint)
{
    FIXME("iface %p, paint_type %d, color %p, id %s, paint %p stub!\n",
            iface, paint_type, color, debugstr_w(id), paint);

    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_doc_CreateStrokeDashArray(ID2D1SvgDocument *iface,
        const D2D1_SVG_LENGTH *dashes, UINT32 dashes_count, ID2D1SvgStrokeDashArray **stroke_dash_array)
{
    FIXME("iface %p, dashes %p, dashes_count %u, stroke_dash_array %p stub!\n",
            iface, dashes, dashes_count, stroke_dash_array);

    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_doc_CreatePointCollection(ID2D1SvgDocument *iface,
        const D2D1_POINT_2F *points, UINT32 points_count, ID2D1SvgPointCollection **point_collection)
{
    FIXME("iface %p, points %p, points_count %u, point_collection %p stub!\n",
            iface, points, points_count, point_collection);

    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE d2d_svg_doc_CreatePathData(ID2D1SvgDocument *iface, const float *segment_data,
        UINT32 segment_data_count, const D2D1_SVG_PATH_COMMAND *commands, UINT32 commands_count,
        ID2D1SvgPathData **path_data)
{
    FIXME("iface %p, segment_data %p, segment_data_count %u, commands %p, commands_count %u, "
            "path_data %p stub!\n",
            iface, segment_data, segment_data_count, commands, commands_count, path_data);

    return E_NOTIMPL;
}

static const struct ID2D1SvgDocumentVtbl d2d_svg_doc_vtbl =
{
    d2d_svg_doc_QueryInterface,
    d2d_svg_doc_AddRef,
    d2d_svg_doc_Release,
    d2d_svg_doc_GetFactory,
    d2d_svg_doc_SetViewportSize,
    d2d_svg_doc_GetViewportSize,
    d2d_svg_doc_SetRoot,
    d2d_svg_doc_GetRoot,
    d2d_svg_doc_FindElementById,
    d2d_svg_doc_Serialize,
    d2d_svg_doc_Deserialize,
    d2d_svg_doc_CreatePaint,
    d2d_svg_doc_CreateStrokeDashArray,
    d2d_svg_doc_CreatePointCollection,
    d2d_svg_doc_CreatePathData,
};

HRESULT d2d_svg_doc_create(struct d2d_device_context *context, IStream *input_xml_stream,
        D2D1_SIZE_F viewport_size, struct d2d_svg_doc **doc)
{
    struct d2d_svg_element *root = NULL;

    if (viewport_size.width <= 0.0 || viewport_size.height <= 0.0)
        return E_INVALIDARG;

    if (!(*doc = calloc(1, sizeof(**doc))))
        return E_OUTOFMEMORY;

    (*doc)->ID2D1SvgDocument_iface.lpVtbl = &d2d_svg_doc_vtbl;
    (*doc)->refcount = 1;
    ID2D1Factory_AddRef((*doc)->factory = context->factory);
    (*doc)->viewport_size = viewport_size;

    if (input_xml_stream)
        root = svg_parse_xml_stream(*doc, input_xml_stream);
    if (!root)
        root = d2d_svg_element_create(*doc, L"svg", FALSE);
    if (root)
        (*doc)->root = &root->ID2D1SvgElement_iface;

    TRACE("Created svg document %p (root %p).\n", *doc, (*doc)->root);

    return S_OK;
}
