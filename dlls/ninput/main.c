/*
 * Copyright 2018 Andrey Gusev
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

#include "windef.h"
#include "winbase.h"
#include "wine/debug.h"

#include "interactioncontext.h"

WINE_DEFAULT_DEBUG_CHANNEL(ninput);

struct interaction_context
{
    BOOL filter_pointers;
    BOOL ui_feedback;
    UINT32 measurement_units;
    INTERACTION_CONFIGURATION_FLAGS config_flags[INTERACTION_ID_CROSS_SLIDE];
    INTERACTION_CONTEXT_OUTPUT_CALLBACK callback;
    void *callback_data;
    INTERACTION_STATE state;

    POINTER_INFO *buffer;
    UINT32 buffer_count;
    UINT32 buffer_cap;

    BOOL down_active;
    BOOL down_secondary;
    BOOL moved_too_far;
    UINT32 down_pointer_id;
    POINTER_INPUT_TYPE down_input_type;
    float down_x;
    float down_y;
};

static struct interaction_context *context_from_handle(HINTERACTIONCONTEXT handle)
{
    return (struct interaction_context *)handle;
}

static void pointer_coords(const struct interaction_context *context, const POINTER_INFO *info,
        float *x, float *y)
{
    *x = (float)info->ptPixelLocation.x;
    *y = (float)info->ptPixelLocation.y;
}

static void process_pointer_packet(struct interaction_context *context, const POINTER_INFO *info)
{
    float x, y;
    BOOL is_down, is_up, is_secondary;

    TRACE("pkt id=%u type=%lu flags=%#x btn=%u px=(%ld,%ld) hm=(%ld,%ld) down_active=%d tap_cfg=%#x\n",
          info->pointerId, (unsigned long)info->pointerType, info->pointerFlags, info->ButtonChangeType,
          info->ptPixelLocation.x, info->ptPixelLocation.y,
          info->ptHimetricLocation.x, info->ptHimetricLocation.y,
          context->down_active, context->config_flags[INTERACTION_ID_TAP - 1]);

    pointer_coords(context, info, &x, &y);

    is_down = (!context->down_active && (info->pointerFlags & (POINTER_FLAG_DOWN | POINTER_FLAG_INCONTACT))) ||
              info->ButtonChangeType == POINTER_CHANGE_FIRSTBUTTON_DOWN ||
              info->ButtonChangeType == POINTER_CHANGE_SECONDBUTTON_DOWN;
    is_up = (context->down_active && info->pointerId == context->down_pointer_id &&
             !(info->pointerFlags & POINTER_FLAG_INCONTACT)) ||
            (info->pointerFlags & POINTER_FLAG_UP) ||
            info->ButtonChangeType == POINTER_CHANGE_FIRSTBUTTON_UP ||
            info->ButtonChangeType == POINTER_CHANGE_SECONDBUTTON_UP;
    is_secondary = info->ButtonChangeType == POINTER_CHANGE_SECONDBUTTON_DOWN ||
                   info->ButtonChangeType == POINTER_CHANGE_SECONDBUTTON_UP ||
                   (info->pointerFlags & POINTER_FLAG_SECONDBUTTON);

    if (is_down)
    {
        context->down_active = TRUE;
        context->down_secondary = is_secondary;
        context->moved_too_far = FALSE;
        context->down_pointer_id = info->pointerId;
        context->down_input_type = info->pointerType ? info->pointerType : PT_MOUSE;
        context->down_x = x;
        context->down_y = y;
        context->state = INTERACTION_STATE_IN_INTERACTION;
        return;
    }

    if (context->down_active && info->pointerId == context->down_pointer_id)
    {
        float dx = x - context->down_x;
        float dy = y - context->down_y;
        float thresh = 24.0f;

        if (dx * dx + dy * dy > thresh * thresh)
            context->moved_too_far = TRUE;

        if (is_up)
        {
            BOOL secondary = context->down_secondary || is_secondary;
            BOOL moved = context->moved_too_far;
            POINTER_INPUT_TYPE input_type = context->down_input_type;

            context->down_active = FALSE;
            context->state = INTERACTION_STATE_IDLE;

            if (!moved && context->callback)
            {
                INTERACTION_CONTEXT_OUTPUT out;
                memset(&out, 0, sizeof(out));
                out.inputType = input_type;
                out.x = x;
                out.y = y;
                out.interactionFlags = INTERACTION_FLAG_BEGIN | INTERACTION_FLAG_END;
                out.arguments.tap.count = 1;

                if (secondary &&
                    (context->config_flags[INTERACTION_ID_SECONDARY_TAP - 1] & INTERACTION_CONFIGURATION_FLAG_SECONDARY_TAP))
                {
                    out.interactionId = INTERACTION_ID_SECONDARY_TAP;
                    TRACE("emitting SECONDARY_TAP at (%.1f, %.1f)\n", x, y);
                    context->callback(context->callback_data, &out);
                }
                else if (!secondary &&
                         (context->config_flags[INTERACTION_ID_TAP - 1] & INTERACTION_CONFIGURATION_FLAG_TAP))
                {
                    out.interactionId = INTERACTION_ID_TAP;
                    TRACE("emitting TAP at (%.1f, %.1f)\n", x, y);
                    context->callback(context->callback_data, &out);
                }
            }
        }
    }
}

HRESULT WINAPI BufferPointerPacketsInteractionContext(HINTERACTIONCONTEXT handle,
        UINT32 entries_count, const POINTER_INFO *pointer_info)
{
    struct interaction_context *context = context_from_handle(handle);
    UINT32 needed;

    TRACE("context %p, entries_count %u, pointer_info %p.\n", context, entries_count, pointer_info);

    if (!context)
        return E_HANDLE;
    if (!entries_count)
        return E_INVALIDARG;
    if (!pointer_info)
        return E_POINTER;

    needed = context->buffer_count + entries_count;
    if (needed > context->buffer_cap)
    {
        UINT32 new_cap = context->buffer_cap ? context->buffer_cap * 2 : 16;
        POINTER_INFO *new_buf;
        while (new_cap < needed) new_cap *= 2;
        if (!(new_buf = realloc(context->buffer, new_cap * sizeof(*new_buf))))
            return E_OUTOFMEMORY;
        context->buffer = new_buf;
        context->buffer_cap = new_cap;
    }

    memcpy(&context->buffer[context->buffer_count], pointer_info, entries_count * sizeof(*pointer_info));
    context->buffer_count += entries_count;

    return S_OK;
}

HRESULT WINAPI CreateInteractionContext(HINTERACTIONCONTEXT *handle)
{
    struct interaction_context *context;

    TRACE("handle %p.\n", handle);

    if (!handle)
        return E_POINTER;

    if (!(context = calloc(1, sizeof(*context))))
        return E_OUTOFMEMORY;

    context->filter_pointers = TRUE;
    context->ui_feedback = TRUE;

    TRACE("Created context %p.\n", context);

    *handle = (HINTERACTIONCONTEXT)context;

    return S_OK;
}

HRESULT WINAPI DestroyInteractionContext(HINTERACTIONCONTEXT handle)
{
    struct interaction_context *context = context_from_handle(handle);

    TRACE("context %p.\n", context);

    if (!context)
        return E_HANDLE;

    free(context->buffer);
    free(context);
    return S_OK;
}

HRESULT WINAPI GetPropertyInteractionContext(HINTERACTIONCONTEXT handle,
        INTERACTION_CONTEXT_PROPERTY property, UINT32 *value)
{
    struct interaction_context *context = context_from_handle(handle);

    TRACE("context %p, property %#x, value %p.\n", context, property, value);

    if (!context)
        return E_HANDLE;
    if (!value)
        return E_POINTER;

    switch (property)
    {
        case INTERACTION_CONTEXT_PROPERTY_MEASUREMENT_UNITS:
            FIXME("Unhandled property %#x.\n", property);
            *value = 0;
            return E_NOTIMPL;

        case INTERACTION_CONTEXT_PROPERTY_INTERACTION_UI_FEEDBACK:
            *value = context->ui_feedback;
            return S_OK;

        case INTERACTION_CONTEXT_PROPERTY_FILTER_POINTERS:
            *value = context->filter_pointers;
            return S_OK;

        default:
            WARN("Invalid property %#x.\n", property);
            return E_INVALIDARG;
    }
}

HRESULT WINAPI GetStateInteractionContext(HINTERACTIONCONTEXT handle,
        const POINTER_INFO *pointer_info, INTERACTION_STATE *state)
{
    struct interaction_context *context = context_from_handle(handle);

    TRACE("context %p, pointer_info %p, state %p.\n", context, pointer_info, state);

    if (!context)
        return E_HANDLE;
    if (!state)
        return E_POINTER;

    *state = context->state;
    return S_OK;
}

HRESULT WINAPI SetPropertyInteractionContext(HINTERACTIONCONTEXT handle,
        INTERACTION_CONTEXT_PROPERTY property, UINT32 value)
{
    struct interaction_context *context = context_from_handle(handle);

    TRACE("context %p, property %#x, value %#x.\n", context, property, value);

    if (!context)
        return E_HANDLE;

    switch (property)
    {
        case INTERACTION_CONTEXT_PROPERTY_MEASUREMENT_UNITS:
            FIXME("Unhandled property %#x.\n", property);
            return E_NOTIMPL;

        case INTERACTION_CONTEXT_PROPERTY_INTERACTION_UI_FEEDBACK:
            if (value != FALSE && value != TRUE)
                return E_INVALIDARG;
            context->ui_feedback = value;
            return S_OK;

        case INTERACTION_CONTEXT_PROPERTY_FILTER_POINTERS:
            if (value != FALSE && value != TRUE)
                return E_INVALIDARG;
            context->filter_pointers = value;
            return S_OK;

        default:
            WARN("Invalid property %#x.\n", property);
            return E_INVALIDARG;
    }
}

HRESULT WINAPI SetInteractionConfigurationInteractionContext(HINTERACTIONCONTEXT handle,
        UINT32 count, const INTERACTION_CONTEXT_CONFIGURATION *configuration)
{
    struct interaction_context *context = context_from_handle(handle);

    FIXME("context %p, count %u, configuration %p: semi-stub!.\n", context, count, configuration);

    if (!context)
        return E_HANDLE;
    if (!count)
        return E_INVALIDARG;
    if (!configuration)
        return E_POINTER;

    for (unsigned int i = 0; i < count; i++)
    {
        if (configuration[i].interactionId == INTERACTION_ID_NONE ||
                configuration[i].interactionId > INTERACTION_ID_CROSS_SLIDE)
            return E_INVALIDARG;
    }

    for (unsigned int i = 0; i < count; i++)
    {
        unsigned int index = configuration[i].interactionId - 1;
        context->config_flags[index] = configuration[i].enable;
    }

    return S_OK;
}

HRESULT WINAPI GetInteractionConfigurationInteractionContext(HINTERACTIONCONTEXT handle,
        UINT32 count, INTERACTION_CONTEXT_CONFIGURATION *configuration)
{
    struct interaction_context *context = context_from_handle(handle);

    FIXME("context %p, count %u, configuration %p: semi-stub!\n", context, count, configuration);

    if (!context)
        return E_HANDLE;
    if (!count)
        return S_OK;
    if (!configuration)
        return E_POINTER;

    for (unsigned int i = 0; i < count; i++)
    {
        if (configuration[i].interactionId == INTERACTION_ID_NONE ||
                configuration[i].interactionId > INTERACTION_ID_CROSS_SLIDE)
            return E_INVALIDARG;
    }

    for (unsigned int i = 0; i < count; i++)
    {
        unsigned int index = configuration[i].interactionId - 1;
        configuration[i].enable = context->config_flags[index];
    }

    return S_OK;
}

HRESULT WINAPI RegisterOutputCallbackInteractionContext(HINTERACTIONCONTEXT handle,
        INTERACTION_CONTEXT_OUTPUT_CALLBACK callback, void *data)
{
    struct interaction_context *context = context_from_handle(handle);

    TRACE("context %p, callback %p, data %p.\n", context, callback, data);

    if (!context)
        return E_HANDLE;

    context->callback = callback;
    context->callback_data = data;
    return S_OK;
}

HRESULT WINAPI ProcessBufferedPacketsInteractionContext(HINTERACTIONCONTEXT handle)
{
    struct interaction_context *context = context_from_handle(handle);
    UINT32 count;
    POINTER_INFO *packets;

    TRACE("context %p (buffered=%u).\n", context, context ? context->buffer_count : 0);

    if (!context)
        return E_HANDLE;

    if (!context->buffer_count)
        return S_OK;

    /* Copy out before invoking callbacks in case callback re-enters or resets context */
    count = context->buffer_count;
    packets = malloc(count * sizeof(*packets));
    if (!packets)
        return E_OUTOFMEMORY;
    memcpy(packets, context->buffer, count * sizeof(*packets));
    context->buffer_count = 0;

    for (UINT32 i = 0; i < count; i++)
        process_pointer_packet(context, &packets[i]);

    free(packets);
    return S_OK;
}

HRESULT WINAPI ProcessInertiaInteractionContext(HINTERACTIONCONTEXT context)
{
    FIXME("context %p: stub!\n", context);
    return E_NOTIMPL;
}

/* Undocumented function at ordinal 2502 */
HRESULT WINAPI NINPUT_2502(HINTERACTIONCONTEXT *context, void *p1, void *p2)
{
    FIXME("context %p p1 %p p2 %p: stub!\n", context, p1, p2);

    if (!context)
        return E_HANDLE;

    return S_OK;
}

LRESULT WINAPI DefaultInputHandler(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    FIXME("(%p, %#x, %Ix, %Ix): stub\n", hwnd, msg, wparam, lparam);
    return 0;
}

HRESULT WINAPI AddPointerInteractionContext(HINTERACTIONCONTEXT handle, UINT32 pointer_id)
{
    FIXME("(%p, %u): stub\n", handle, pointer_id);
    if (!handle) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI RemovePointerInteractionContext(HINTERACTIONCONTEXT handle, UINT32 pointer_id)
{
    FIXME("(%p, %u): stub\n", handle, pointer_id);
    if (!handle) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI ResetInteractionContext(HINTERACTIONCONTEXT handle)
{
    struct interaction_context *context = context_from_handle(handle);

    TRACE("(%p)\n", handle);
    if (!context) return E_HANDLE;
    context->buffer_count = 0;
    context->down_active = FALSE;
    context->state = INTERACTION_STATE_IDLE;
    return S_OK;
}

HRESULT WINAPI StopInteractionContext(HINTERACTIONCONTEXT handle)
{
    struct interaction_context *context = context_from_handle(handle);

    TRACE("(%p)\n", handle);
    if (!context) return E_HANDLE;
    context->buffer_count = 0;
    context->down_active = FALSE;
    context->state = INTERACTION_STATE_IDLE;
    return S_OK;
}

HRESULT WINAPI GetCrossSlideParameterInteractionContext(HINTERACTIONCONTEXT handle,
        DWORD threshold, float *distance)
{
    FIXME("(%p, %lu, %p): stub\n", handle, threshold, distance);
    if (!handle) return E_HANDLE;
    if (!distance) return E_POINTER;
    *distance = 0.0f;
    return S_OK;
}

HRESULT WINAPI SetCrossSlideParametersInteractionContext(HINTERACTIONCONTEXT handle,
        UINT32 count, void *params)
{
    FIXME("(%p, %u, %p): stub\n", handle, count, params);
    if (!handle) return E_HANDLE;
    if (!count || !params) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI GetHoldParameterInteractionContext(HINTERACTIONCONTEXT handle, UINT32 param, float *value)
{
    FIXME("(%p, %u, %p): stub\n", handle, param, value);
    if (!handle) return E_HANDLE;
    if (!value) return E_POINTER;
    *value = 0.0f;
    return S_OK;
}

HRESULT WINAPI SetHoldParameterInteractionContext(HINTERACTIONCONTEXT handle, UINT32 param, float value)
{
    FIXME("(%p, %u, %f): stub\n", handle, param, value);
    if (!handle) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI GetInertiaParameterInteractionContext(HINTERACTIONCONTEXT handle,
        DWORD param, float *value)
{
    FIXME("(%p, %lu, %p): stub\n", handle, param, value);
    if (!handle) return E_HANDLE;
    if (!value) return E_POINTER;
    *value = 0.0f;
    return S_OK;
}

HRESULT WINAPI SetInertiaParameterInteractionContext(HINTERACTIONCONTEXT handle,
        DWORD param, float value)
{
    FIXME("(%p, %lu, %f): stub\n", handle, param, value);
    if (!handle) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI GetMouseWheelParameterInteractionContext(HINTERACTIONCONTEXT handle,
        DWORD param, float *value)
{
    FIXME("(%p, %lu, %p): stub\n", handle, param, value);
    if (!handle) return E_HANDLE;
    if (!value) return E_POINTER;
    *value = 0.0f;
    return S_OK;
}

HRESULT WINAPI SetMouseWheelParameterInteractionContext(HINTERACTIONCONTEXT handle,
        DWORD param, float value)
{
    FIXME("(%p, %lu, %f): stub\n", handle, param, value);
    if (!handle) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI GetTapParameterInteractionContext(HINTERACTIONCONTEXT handle, UINT32 param, float *value)
{
    FIXME("(%p, %u, %p): stub\n", handle, param, value);
    if (!handle) return E_HANDLE;
    if (!value) return E_POINTER;
    *value = 0.0f;
    return S_OK;
}

HRESULT WINAPI SetTapParameterInteractionContext(HINTERACTIONCONTEXT handle, UINT32 param, float value)
{
    FIXME("(%p, %u, %f): stub\n", handle, param, value);
    if (!handle) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI GetTranslationParameterInteractionContext(HINTERACTIONCONTEXT handle, UINT32 param, float *value)
{
    FIXME("(%p, %u, %p): stub\n", handle, param, value);
    if (!handle) return E_HANDLE;
    if (!value) return E_POINTER;
    *value = 0.0f;
    return S_OK;
}

HRESULT WINAPI SetTranslationParameterInteractionContext(HINTERACTIONCONTEXT handle, UINT32 param, float value)
{
    FIXME("(%p, %u, %f): stub\n", handle, param, value);
    if (!handle) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI ProcessPointerFramesInteractionContext(HINTERACTIONCONTEXT handle, UINT32 entries_count,
        UINT32 pointer_count, const POINTER_INFO *pointer_info)
{
    HRESULT hr;

    TRACE("(%p, %u, %u, %p)\n", handle, entries_count, pointer_count, pointer_info);
    if (!handle) return E_HANDLE;
    if (!entries_count || !pointer_count) return E_INVALIDARG;
    if (!pointer_info) return E_POINTER;

    hr = BufferPointerPacketsInteractionContext(handle, entries_count * pointer_count, pointer_info);
    if (FAILED(hr)) return hr;
    return ProcessBufferedPacketsInteractionContext(handle);
}

HRESULT WINAPI RegisterOutputCallbackInteractionContext2(HINTERACTIONCONTEXT handle, void *callback, void *data)
{
    FIXME("(%p, %p, %p): stub\n", handle, callback, data);
    if (!handle) return E_HANDLE;
    return S_OK;
}

HRESULT WINAPI SetPivotInteractionContext(HINTERACTIONCONTEXT handle, float x, float y, float radius)
{
    FIXME("(%p, %f, %f, %f): stub\n", handle, x, y, radius);
    if (!handle) return E_HANDLE;
    return S_OK;
}
